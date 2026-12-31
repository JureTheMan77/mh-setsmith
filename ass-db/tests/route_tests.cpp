//
// The ways of the monsters: made up walks, and with the ISO in SETSMITH_ISO those of the game.
//

#include <algorithm>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <format>
#include <iostream>
#include <numeric>
#include <ranges>
#include <set>
#include <stop_token>
#include <string>
#include <vector>

#include "game/fight_sources.h"
#include "game/game_data.h"
#include "game/route_summary.h"
#include "iso/iso_image.h"

namespace {
    constexpr int skipped = 77;

    int checks = 0;
    int failures = 0;

    void check(const bool ok, const std::string& what) {
        checks++;
        if (!ok) {
            failures++;
            std::cout << "FAILED: " << what << "\n";
        }
    }

    std::string told(const std::vector<int>& areas) {
        std::string out;
        for (const int area : areas) {
            out += std::format("{}{}", out.empty() ? "" : " ", area);
        }
        return out;
    }

    void check_round(const game::creature_route& route, const std::vector<int>& round, const bool returns, const std::string& what) {
        check(route.round == round && route.returns == returns, std::format("{}: {}{}", what, told(route.round), route.returns ? " and again" : ""));
    }

    game::creature_route after(const std::vector<int>& areas) {
        std::vector<game::area_visit> walk;
        for (const int area : areas) {
            walk.push_back({.area = area, .frames = 100});
        }
        return game::summary_of(walk);
    }

    void a_round_is_found() {
        check_round(after({1, 2, 3, 1, 2, 3, 1, 2}), {1, 2, 3}, true, "a plain round");
        check_round(after({9, 1, 2, 3, 1, 2, 3, 1, 2}), {1, 2, 3}, true, "it comes from outside of the round");
        check_round(after({8, 6, 4, 5, 4, 2, 4, 7, 8, 6, 4, 5, 4, 2, 4, 7, 8, 6}), {8, 6, 4, 5, 4, 2, 4, 7}, true, "a round that crosses itself");
        check_round(after({1, 2, 3, 1, 2, 3, 1, 3, 2, 1, 2, 3, 1, 2, 3}), {1, 2, 3}, true, "the usual one of two rounds");
        check_round(after({1, 2, 1, 2, 1}), {1, 2}, true, "there and back");
        check_round(after({1, 2, 3, 1, 2, 0}), {1, 2, 3}, true, "nothing is known of what comes after the last area");
    }

    void a_round_ends_with_the_walk() {
        check_round(after({1, 2, 3, 1, 2, 3, 1, 0, 4}), {1, 2, 3}, true, "two new areas at the end");
        check_round(after({1, 2, 3, 1, 2, 4, 5}), {1, 2, 3}, true, "the same after the first of two ways");
    }

    void a_way_without_return() {
        check_round(after({1, 2, 3, 4, 5}), {1, 2, 3, 4, 5}, false, "it stays at the end");
        check_round(after({8}), {8}, false, "it never leaves");
        check(after({8}).ways.empty(), "no way without a move");
        check_round(after({}), {}, false, "no walk");
    }

    void time_and_ways_are_counted() {
        const game::creature_route route = game::summary_of({{1, 100}, {2, 50}, {1, 100}, {3, 200}, {1, 50}});
        check(route.areas == std::vector<game::route_area>{{.area = 1, .share = 0.5}, {.area = 3, .share = 0.4}, {.area = 2, .share = 0.1}}, "the longest area first");
        check(route.ways == std::vector<game::route_way>{{1, 2, 1}, {1, 3, 1}, {2, 1, 1}, {3, 1, 1}}, "every way once");
        const std::vector<game::route_way> ways = after({1, 2, 1, 3, 1, 3}).ways;
        check(!ways.empty() && ways.front() == game::route_way{1, 3, 2}, "the most frequent way first");
    }

    void the_middle_of_its_stay_is_found() {
        const game::creature_route route = game::summary_of({{1, 100, 10, 20}, {2, 50, 7, 8}, {1, 300, 50, 60}});
        check(route.areas.size() == 2 && route.areas.at(0).x == 40 && route.areas.at(0).z == 50, "every frame counts the same");
        check(route.areas.size() == 2 && route.areas.at(1).x == 7 && route.areas.at(1).z == 8, "the only stay in an area");
    }

    // the tables tell which ways there are, nobody has gone them yet
    void the_tables_know_no_way(const game::data& game) {
        check(!game.routes.empty() && std::ranges::all_of(game.routes, [](const game::creature_route& one) { return one.round.empty() && one.kind > 0; }), "the ways are only planned");
    }

    // the second Rajang has no fights of its own
    void a_monster_brings_its_ways(const game::data& game, const game::fight_sources& sources) {
        const auto rajang = std::ranges::find(sources.get_monsters(), 53, &game::monster::kind);
        int last = 0;
        int all_told = 0;
        const game::simulated_monsters one = sources.simulate_one(static_cast<std::size_t>(rajang - sources.get_monsters().begin()), {.progress = [&](const int done, const int all) {
            check(done == last + 1 && (all_told == 0 || all == all_told), "the fights and the ways are counted together");
            last = done;
            all_told = all;
        }});
        check(last == all_told && last > 0, "all of it is told");
        check(one.monsters.size() == 1 && one.monsters.front().fought && one.routes.size() == game.routes.size(), "one monster with the list of the ways");
        for (std::size_t number = 0; number < one.routes.size(); number++) {
            const game::creature_route& route = one.routes[number];
            const bool own = route.kind == 53 || route.kind == 89;
            check(own ? route.round == game.routes[number].round && route.areas == game.routes[number].areas : route.round.empty(), std::format("way {} of monster {} with Rajang", number, route.kind));
        }
    }

    const game::creature_route& route_in(const game::data& game, const int quest, const int kind) {
        const auto found = std::ranges::find(game.quests, quest, &game::quest::id);
        const auto one = std::ranges::find(found->creatures, kind, &game::quest_creature::kind);
        return game.routes.at(one->route.value());
    }

    void every_large_monster_has_a_way(const game::data& game) {
        for (const auto* const list : {&game.quests, &game.event_quests}) {
            for (const game::quest& quest : *list) {
                const auto map = std::ranges::find(game.maps, quest.map, &game::map_sheet::number);
                const int areas = static_cast<int>(map->areas.size());
                for (const game::quest_creature& one : quest.creatures) {
                    const bool large = std::ranges::find(game.creatures, one.kind, &game::creature::kind)->large;
                    const std::string name = std::format("monster {} of quest {}", one.kind, quest.id);
                    check(one.route.has_value() == (large && areas > 2), name + " and its route");
                    if (!one.route) {
                        continue;
                    }
                    const game::creature_route& route = game.routes.at(*one.route);
                    check(route.kind == one.kind && route.map == quest.map, name + " has the route of another one");
                    check(!route.round.empty() && !route.areas.empty(), name + " is somewhere");
                    check(route.returns ? route.round.size() > 1 : route.round.size() == route.ways.size() + 1, name + " goes round or to an end");
                    const auto known = [&](const int area) { return area >= 0 && area < areas; };
                    check(std::ranges::all_of(route.round, known) && std::ranges::all_of(route.areas | std::views::transform(&game::route_area::area), known) && (!route.nest || known(route.nest->area)), name + " stays on its map");
                    const double width = map->two_floors ? 320 : 160;
                    const auto drawn = [&](const game::picture_spot& spot) { return spot.x > 0 && spot.x < width && spot.y > 0 && spot.y < 160; };
                    check(std::ranges::all_of(route.areas, drawn, &game::route_area::spot) && (!route.nest || drawn(route.nest->spot)), name + " stays on the picture");
                    const double all = std::ranges::fold_left(route.areas | std::views::transform(&game::route_area::share), 0.0, std::plus());
                    check(std::abs(all - 1) < 1e-9, name + " spends all of its time");
                }
            }
        }
    }

    // Subfile 6046 holds two ways of Khezu through the Snowy Mountains: the rooms 100, 99, 94, 96, 97 and 96, 94, 100, 97. It flies over the areas between them.
    void khezu_goes_as_its_file_says(const game::data& game) {
        const game::creature_route& route = route_in(game, 101, 15);
        const auto map = std::ranges::find(game.maps, route.map, &game::map_sheet::number);
        const auto labels = route.areas | std::views::transform([&](const game::route_area& one) { return map->areas.at(static_cast<std::size_t>(one.area)).label.value(); }) | std::ranges::to<std::set>();
        check(labels == std::set{1, 3, 5, 6, 7, 8}, std::format("Khezu is in {} areas", labels.size()));
        check(route.returns, "Khezu goes round");
        check(route.nest && map->areas.at(static_cast<std::size_t>(route.nest->area)).label == 3, "Khezu sleeps in the cave");
    }

    // the night has rooms of its own, a monster of the day must not get into them
    void nests_are_where_hunters_know_them(const game::data& game) {
        const auto nest_of = [&](const int quest, const int kind) {
            const game::creature_route& route = route_in(game, quest, kind);
            const auto map = std::ranges::find(game.maps, route.map, &game::map_sheet::number);
            return route.nest ? map->areas.at(static_cast<std::size_t>(route.nest->area)).label.value_or(-1) : -1;
        };
        check(nest_of(1201, 75) == 3, "Tigrex sleeps in the cave of the Snowy Mountains");
    }

    // Lao-Shan Lung only goes forward
    void lao_shan_lung_does_not_return(const game::data& game) {
        const auto route = std::ranges::find(game.routes, 7, &game::creature_route::kind);
        check(route != game.routes.end() && !route->returns && std::ranges::is_sorted(route->round), "the way of Lao-Shan Lung");
    }
}

int main() {
    a_round_is_found();
    a_round_ends_with_the_walk();
    a_way_without_return();
    time_and_ways_are_counted();
    the_middle_of_its_stay_is_found();
    const char* const path = std::getenv("SETSMITH_ISO");
    const bool has_game = path != nullptr && std::filesystem::is_regular_file(path);
    if (has_game) {
        try {
            const iso::iso_image image(path);
            game::data game = game::read_tables(image);
            the_tables_know_no_way(game);
            const game::fight_sources sources(image, game);
            game.routes = sources.follow_all({});
            a_monster_brings_its_ways(game, sources);
            every_large_monster_has_a_way(game);
            khezu_goes_as_its_file_says(game);
            nests_are_where_hunters_know_them(game);
            lao_shan_lung_does_not_return(game);
        }
        catch (const std::exception& error) {
            check(false, std::string("the game threw ") + error.what());
        }
    }
    std::cout << checks - failures << "/" << checks << " checks passed\n";
    if (failures > 0) {
        return 1;
    }
    return has_game ? 0 : skipped;
}
