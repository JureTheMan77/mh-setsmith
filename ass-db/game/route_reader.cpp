#include "route_reader.h"

#include <algorithm>
#include <cstddef>
#include <format>
#include <map>
#include <stdexcept>
#include <string>
#include <utility>

#include "job_runner.h"
#include "monster_fight.h"
#include "route_summary.h"

namespace {
    constexpr int half_an_hour = 30 * 60 * 30;

    // A hunter weakens the monster after so many frames. Some flee at once and others only when they have lost the hunter.
    constexpr int before_the_worst = 3000;
    constexpr int before_it_is_lost = 3300;
    constexpr int longest_flight = 20000;
    constexpr int longest_flight_unseen = 9000;

    constexpr std::uint32_t seed = 1;

    // fields of a monster in a quest, the way depends on nothing else in it
    constexpr std::size_t first_choice_at = 0x2;
    constexpr std::size_t first_choice_length = 2;
    constexpr std::size_t second_choice_at = 0x18;
    constexpr std::size_t second_choice_length = 4;

    constexpr std::size_t areas_to_go = 2;

    struct walk_key {
        int kind;
        int map;
        std::string choices;

        auto operator<=>(const walk_key&) const = default;
    };

    struct walk_job {
        const game::map_sheet* map;
        const game::monster_files* files;
        game::fight_setup setup;
    };

    int area_of(const game::map_sheet& map, const int room, const int kind) {
        const auto found = std::ranges::find(map.areas, room, &game::map_area::room);
        if (found == map.areas.end()) {
            throw std::runtime_error(std::format("Monster {} went from the map {} into the room {}", kind, map.number, room));
        }
        return static_cast<int>(found - map.areas.begin());
    }

    void check_stop(const std::stop_token& stop) {
        if (stop.stop_requested()) {
            throw game::reading_stopped();
        }
    }

    std::vector<game::area_visit> walk_of(const game::code_modules& modules, const walk_job& job, const std::stop_token& stop) {
        game::monster_fight monster(modules, *job.files, job.setup);
        std::vector<game::area_visit> out;
        int room = -1;
        for (int frame = 0; frame < half_an_hour; frame++) {
            monster.walk();
            if (monster.get_room() != room) {
                check_stop(stop);
                room = monster.get_room();
                out.push_back({area_of(*job.map, room, job.setup.kind), 0});
            }
            out.back().frames++;
            out.back().x += monster.get_x();
            out.back().z += monster.get_z();
        }
        for (game::area_visit& one : out) {
            one.x /= one.frames;
            one.z /= one.frames;
        }
        return out;
    }

    std::optional<game::route_nest> nest_of(const game::code_modules& modules, const walk_job& job, const bool loses_hunter, const std::stop_token& stop) {
        game::monster_fight monster(modules, *job.files, job.setup);
        monster.see_hunter(true);
        for (int frame = 0; frame < (loses_hunter ? longest_flight_unseen : longest_flight); frame++) {
            if (frame >= before_the_worst) {
                monster.wear_out();
            }
            if (loses_hunter && frame == before_it_is_lost) {
                monster.see_hunter(false);
            }
            monster.walk();
            if (monster.is_asleep()) {
                return game::route_nest{.area = area_of(*job.map, monster.get_room(), job.setup.kind), .x = monster.get_x(), .z = monster.get_z()};
            }
            if (frame % 1000 == 0) {
                check_stop(stop);
            }
        }
        return std::nullopt;
    }
}

std::vector<game::creature_route> game::plan_routes(const std::vector<map_sheet>& maps, const std::vector<creature>& creatures, const std::vector<quest*>& quests) {
    std::map<walk_key, std::size_t> known;
    std::vector<creature_route> out;
    for (quest* const one : quests) {
        const auto map = std::ranges::find(maps, one->map, &map_sheet::number);
        for (quest_creature& monster : one->creatures) {
            const auto kind = std::ranges::find(creatures, monster.kind, &creature::kind);
            if (map == maps.end() || map->areas.size() <= areas_to_go || kind == creatures.end() || !kind->large) {
                continue;
            }
            const std::string choices = monster.record.substr(first_choice_at, first_choice_length) + monster.record.substr(second_choice_at, second_choice_length);
            const auto [found, added] = known.try_emplace({monster.kind, one->map, choices}, out.size());
            if (added) {
                out.push_back({.kind = monster.kind, .map = one->map, .room = monster.room, .record = monster.record});
            }
            monster.route = found->second;
        }
    }
    return out;
}

void game::follow_routes(const code_modules& modules, const std::vector<map_sheet>& maps, const std::function<const monster_files&(int kind)>& files_of, const std::vector<std::size_t>& numbers, std::vector<creature_route>& routes, const motion_watch& watch) {
    std::vector<walk_job> jobs;
    for (const std::size_t number : numbers) {
        const creature_route& route = routes.at(number);
        const auto map = std::ranges::find(maps, route.map, &map_sheet::number);
        if (map == maps.end()) {
            throw std::runtime_error(std::format("Monster {} goes through the unknown map {}", route.kind, route.map));
        }
        jobs.push_back({&*map, &files_of(route.kind), {.kind = route.kind, .place = {route.map, route.room, route.record}, .seed = seed, .alone = true}});
    }
    work_off(jobs.size(), watch, [&](const std::size_t at, const std::stop_token& stop) {
        const walk_job& job = jobs.at(at);
        creature_route followed = summary_of(walk_of(modules, job, stop));
        followed.nest = nest_of(modules, job, true, stop);
        if (!followed.nest) {
            followed.nest = nest_of(modules, job, false, stop);
        }
        creature_route& route = routes.at(numbers.at(at));
        route.round = std::move(followed.round);
        route.returns = followed.returns;
        route.areas = std::move(followed.areas);
        route.ways = std::move(followed.ways);
        route.nest = followed.nest;
    });
}
