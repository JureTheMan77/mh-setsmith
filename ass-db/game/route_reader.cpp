#include "route_reader.h"

#include <algorithm>
#include <cstddef>
#include <format>
#include <iterator>
#include <map>
#include <stdexcept>
#include <string>
#include <utility>

#include "job_runner.h"
#include "monster_fight.h"
#include "route_chances.h"
#include "route_summary.h"

namespace {
    constexpr int half_an_hour = 30 * 60 * 30;
    constexpr int longest_walk = 4 * half_an_hour;

    // A hunter weakens the monster after so many frames and hits it until it flees. It sleeps once it has lost the hunter.
    constexpr int before_the_worst = 1000;
    constexpr int between_hits = 30;
    constexpr int before_it_is_lost = 300;
    constexpr int longest_flight = 40000;

    constexpr std::uint32_t seed = 1;
    constexpr int most_walks = 6; // to see every branch

    // fields of a monster in a quest, the way depends on nothing else in it
    constexpr std::size_t first_choice_at = 0x2;
    constexpr std::size_t first_choice_length = 2;
    constexpr std::size_t second_choice_at = 0x18;
    constexpr std::size_t second_choice_length = 4;
    constexpr std::size_t third_choice_at = 0x6;
    constexpr std::size_t third_choice_length = 1;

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

    struct seen_walk {
        std::vector<game::area_visit> visits = {};
        std::vector<game::area_visit> later = {}; // after half an hour, while the chances are not known yet
    };

    // a turned walk goes where no other one went yet
    seen_walk walk_of(const game::code_modules& modules, const walk_job& job, const bool turned, game::route_chances& chances, const std::stop_token& stop) {
        game::monster_fight monster(modules, *job.files, job.setup);
        monster.watch_choices();
        if (turned) {
            monster.turn_choices(chances);
        }
        chances.begin();
        seen_walk out;
        std::optional<game::way_choice> choice; // the last one in the area counts
        int room = -1;
        for (int frame = 0; frame < half_an_hour || (frame < longest_walk && chances.is_open()); frame++) {
            monster.walk();
            std::vector<game::area_visit>& visits = frame < half_an_hour ? out.visits : out.later;
            std::optional<game::way_choice> now = monster.take_choice();
            if (now && (room < 0 || now->area == room)) {
                choice = std::exchange(now, std::nullopt);
            }
            if (visits.empty() && room >= 0) {
                visits.push_back({area_of(*job.map, room, job.setup.kind), 0});
            }
            if (monster.get_room() != room) {
                check_stop(stop);
                const bool first = room < 0;
                room = monster.get_room();
                if (!first && choice) {
                    chances.choose(*std::exchange(choice, std::nullopt));
                }
                chances.come_into(room);
                visits.push_back({area_of(*job.map, room, job.setup.kind), 0});
            }
            if (now) {
                choice = std::move(now);
            }
            visits.back().frames++;
            visits.back().x += monster.get_x();
            visits.back().z += monster.get_z();
        }
        chances.end();
        std::erase_if(out.later, [](const game::area_visit& one) { return one.frames == 0; });
        for (std::vector<game::area_visit>* const visits : {&out.visits, &out.later}) {
            for (game::area_visit& one : *visits) {
                one.x /= one.frames;
                one.z /= one.frames;
            }
        }
        return out;
    }

    // what it did not come into in the time of the first walk
    void add_rare_areas(const std::vector<game::area_visit>& all, game::creature_route& route) {
        for (const game::route_area& one : game::summary_of(all).areas) {
            const bool is_met = std::ranges::any_of(route.ways, [&](const game::route_way& way) { return way.from == one.area || way.to == one.area; });
            if (is_met && !std::ranges::contains(route.areas, one.area, &game::route_area::area)) {
                route.areas.push_back({.area = one.area, .share = 0, .x = one.x, .z = one.z});
            }
        }
    }

    // nothing when it never goes to sleep by itself
    std::optional<game::route_nest> nest_of(const game::code_modules& modules, const walk_job& job, const std::stop_token& stop) {
        game::monster_fight monster(modules, *job.files, job.setup);
        monster.see_hunter(true);
        std::optional<int> fled;
        for (int frame = 0; frame < longest_flight; frame++) {
            if (!fled && monster.is_fleeing()) {
                fled = frame;
            }
            if (fled && frame == *fled + before_it_is_lost) {
                monster.see_hunter(false);
            }
            if (frame >= before_the_worst) {
                monster.wear_out();
                if (!fled && frame % between_hits == 0) {
                    monster.feel_hit();
                }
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
            const std::string choices = monster.record.substr(first_choice_at, first_choice_length) + monster.record.substr(second_choice_at, second_choice_length) + monster.record.substr(third_choice_at, third_choice_length);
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
        route_chances chances;
        seen_walk walk = walk_of(modules, job, false, chances, stop);
        creature_route followed = summary_of(walk.visits);
        std::vector<area_visit> all = std::move(walk.visits);
        all.append_range(walk.later);
        for (int more = 1; more < most_walks && chances.misses_some(); more++) {
            walk = walk_of(modules, job, true, chances, stop);
            all.append_range(walk.visits);
            all.append_range(walk.later);
        }
        followed.chain = lasting_chain(chances.get_chain());
        for (route_stop& stop : followed.chain) {
            stop.area = area_of(*job.map, stop.area, job.setup.kind);
        }
        // a round without any choice
        if (has_end(followed.chain) && followed.returns) {
            followed.chain = chain_of(followed.round, true);
        }
        followed.ways = ways_of(followed.chain);
        add_rare_areas(all, followed);
        followed.nest = nest_of(modules, job, stop);
        creature_route& route = routes.at(numbers.at(at));
        route.round = std::move(followed.round);
        route.returns = followed.returns;
        route.areas = std::move(followed.areas);
        route.ways = std::move(followed.ways);
        route.chain = std::move(followed.chain);
        route.nest = followed.nest;
    });
}
