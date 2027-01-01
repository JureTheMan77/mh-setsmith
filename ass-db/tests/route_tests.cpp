//
// The ways of the monsters: made up walks, and with the ISO in SETSMITH_ISO those of the game.
//

#include <algorithm>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <format>
#include <iostream>
#include <map>
#include <numeric>
#include <ranges>
#include <set>
#include <stdexcept>
#include <stop_token>
#include <string>
#include <utility>
#include <vector>

#include "game/fight_sources.h"
#include "game/game_data.h"
#include "game/route_chain.h"
#include "game/route_chances.h"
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
        check_round(after({}), {}, false, "no walk");
    }

    void time_is_counted() {
        const game::creature_route route = game::summary_of({{1, 100}, {2, 50}, {1, 100}, {3, 200}, {1, 50}});
        check(route.areas == std::vector<game::route_area>{{.area = 1, .share = 0.5}, {.area = 3, .share = 0.4}, {.area = 2, .share = 0.1}}, "the longest area first");
    }

    void check_chance(const game::route_chances& chances, const int from, const int to, const double wanted, const std::string& what) {
        const std::vector<game::route_way> ways = game::ways_of(chances.get_chain());
        const auto found = std::ranges::find_if(ways, [&](const game::route_way& one) { return one.from == from && one.to == to; });
        const double chance = found != ways.end() ? found->chance : 0;
        check(std::abs(chance - wanted) < 1e-9, std::format("{}: {} to {} is {}", what, from, to, chance));
    }

    // the choices of a walk with the areas after each
    void go(game::route_chances& chances, const int first, const std::vector<std::pair<game::way_choice, std::vector<int>>>& walk) {
        chances.begin();
        chances.come_into(first);
        for (const auto& [choice, areas] : walk) {
            chances.choose(choice);
            std::ranges::for_each(areas, [&](const int area) { chances.come_into(area); });
        }
        chances.end();
    }

    // one draw in area 1, a command without a draw leads back from 2 and 3
    void chances_come_from_the_program() {
        const auto out = [](const std::size_t taken) { return game::way_choice{.area = 1, .command = 50, .draws = {{.place = 40, .cases = {24, 8}, .taken = taken}}}; };
        const auto back = [](const int area) { return game::way_choice{.area = area, .command = 60}; };
        game::route_chances chances;
        go(chances, 1, {{out(0), {2}}, {back(2), {1}}, {out(0), {2}}, {back(2), {1}}, {out(0), {2}}});
        check(chances.misses_some() && chances.decides(40), "nobody took the second branch");
        check(chances.rarest(1, 40, {24, 8}) == 1, "the second branch is next");
        check_chance(chances, 1, 2, 1, "the only known way");
        go(chances, 1, {{out(1), {3}}, {back(3), {1}}, {out(1), {3}}, {back(3), {1}}});
        check(!chances.misses_some(), "both branches are known");
        check_chance(chances, 1, 2, 0.75, "24 of 32 cases, however often it went");
        check_chance(chances, 1, 3, 0.25, "8 of 32 cases");
        check_chance(chances, 2, 1, 1, "no choice");
        check_chance(chances, 3, 1, 1, "no choice, from the second walk");
    }

    // the outer draw leaves a quarter to the inner one, a path goes through an area without a choice
    void chances_of_draws_in_draws() {
        const game::way_choice outer{.area = 1, .command = 50, .draws = {{.place = 40, .cases = {24, 8}, .taken = 0}}};
        const auto inner = [](const std::size_t taken) { return game::way_choice{.area = 1, .command = 51, .draws = {{.place = 40, .cases = {24, 8}, .taken = 1}, {.place = 45, .cases = {16, 16}, .taken = taken}}}; };
        game::route_chances chances;
        go(chances, 1, {{outer, {2, 1}}, {inner(0), {3, 1}}, {inner(1), {2, 3, 1}}, {outer, {2, 1}}, {inner(0), {3, 1}}});
        check_chance(chances, 1, 2, 0.875, "both draws lead there");
        check_chance(chances, 1, 3, 0.125, "only the inner one leads there");
        check_chance(chances, 2, 1, 0.75 / 0.875, "the way depends on how it came");
    }

    // the game picks the first path when the monster appears, no draw tells its chance
    void first_path_counts_only_where_nothing_else_is_known() {
        game::route_chances chances;
        chances.begin();
        std::ranges::for_each(std::vector{9, 1, 3, 1}, [&](const int area) { chances.come_into(area); });
        for (const std::size_t taken : {0, 1, 0, 1}) {
            chances.choose({.area = 1, .command = 50, .draws = {{.place = 40, .cases = {16, 16}, .taken = taken}}});
            chances.come_into(taken == 0 ? 2 : 3);
            chances.choose({.area = taken == 0 ? 2 : 3, .command = 60});
            chances.come_into(1);
        }
        chances.end();
        check_chance(chances, 1, 2, 0.5, "16 of 32 cases");
        check_chance(chances, 1, 3, 0.5, "the other 16");
        check_chance(chances, 9, 1, 1, "only the first path leaves it");
    }

    // Velocidrome takes both ways out of an area in turn, its time does not end with a whole turn
    void ways_in_turn_are_equal() {
        game::route_chances chances;
        chances.begin();
        chances.come_into(3);
        for (int step = 0; step < 9; step++) {
            const int there = step % 4 == 0 ? 2 : 10;
            chances.choose(step % 2 == 0 ? game::way_choice{.area = 3, .command = step % 4 == 0 ? 50U : 51U} : game::way_choice{.area = step % 4 == 1 ? 2 : 10, .command = 60});
            chances.come_into(step % 2 == 0 ? there : 3);
        }
        chances.end();
        check_chance(chances, 3, 2, 0.5, "every second time");
        check_chance(chances, 3, 10, 0.5, "the other times");
    }

    // a branch with two ends has a draw in it that nobody watches
    void an_unwatched_draw_is_told() {
        const auto choice = [](const int area) { return game::way_choice{.area = area, .command = 50}; };
        game::route_chances chances;
        bool told = false;
        try {
            go(chances, 1, {{choice(1), {2}}, {choice(2), {1}}, {choice(1), {3}}, {choice(3), {1}}});
        }
        catch (const std::runtime_error&) {
            told = true;
        }
        check(told, "the same choice leads to 2 and to 3");
    }

    void chances_without_a_return() {
        game::route_chances chances;
        go(chances, 1, {{{.area = 1, .command = 50}, {2}}, {{.area = 2, .command = 51}, {3}}});
        check_chance(chances, 1, 2, 1, "the first step");
        check_chance(chances, 2, 3, 1, "the last step");
        check(!chances.misses_some() && game::ways_of(chances.get_chain()).size() == 2, "nothing else is known");
        game::route_chances still;
        go(still, 1, {});
        check(game::ways_of(still.get_chain()).empty() && !still.misses_some(), "it never leaves");
    }

    std::string told(const game::route_chain& chain) {
        std::string out;
        for (const game::route_stop& stop : chain) {
            out += std::format("{}{}:", out.empty() ? "" : ", ", stop.area);
            for (const game::route_turn& turn : stop.turns) {
                out += std::format(" {} {:g}", turn.to, turn.chance);
            }
        }
        return out;
    }

    void check_chain(const game::route_chain& chain, const std::string& wanted, const std::string& what) {
        check(told(chain) == wanted, std::format("{}: {}", what, told(chain)));
    }

    void the_same_stops_are_one() {
        check_chain(game::shortest_chain({{1, {{1, 0.5}, {2, 0.5}}}, {2, {{3, 1}}}, {2, {{4, 1}}}, {3, {{0, 1}}}, {3, {{0, 1}}}}), "1: 1 1, 2: 2 1, 3: 0 1", "two paths with the same areas");
        check_chain(game::shortest_chain({{1, {{1, 1}}}, {2, {{2, 1}}}, {1, {{3, 1}}}, {2, {{0, 1}}}}), "1: 1 1, 2: 0 1", "twice the same round");
        check_chain(game::shortest_chain({{1, {{1, 1}}}, {2, {{2, 1}}}, {1, {{3, 1}}}, {3, {{0, 1}}}}), "1: 1 1, 2: 2 1, 1: 3 1, 3: 0 1", "the same area with another way out");
    }

    // it has drawn in 1 already, but it goes through 2 either way
    void ways_part_where_it_shows() {
        check_chain(game::shortest_chain({{1, {{1, 0.25}, {2, 0.75}}}, {2, {{3, 1}}}, {2, {{4, 1}}}, {3, {{0, 1}}}, {4, {{0, 1}}}}), "1: 1 1, 2: 2 0.75 3 0.25, 4: 0 1, 3: 0 1", "the draw shows after area 2");
    }

    void what_it_leaves_for_good_is_left_out() {
        const game::route_chain begins{{2, {{1, 1}}}, {1, {{2, 1}}}, {2, {{3, 1}}}, {3, {{1, 1}}}};
        check_chain(game::lasting_chain(begins), "1: 1 1, 2: 2 1, 3: 0 1", "it begins in an area of its round");
        check_chain(game::lasting_chain({{9, {{1, 1}}}, {1, {{2, 1}}}, {2, {{1, 1}}}}), "9: 1 1, 1: 2 1, 2: 1 1", "it never comes back to 9");
        check_chain(game::lasting_chain({{1, {{1, 1}}}, {2, {{2, 1}}}, {3}}), "1: 1 1, 2: 2 1, 3:", "it stays in 3");
        const game::route_chain two_rounds{{1, {{1, 0.5}, {2, 0.5}}}, {2, {{3, 1}}}, {3, {{4, 1}}}, {3, {{5, 1}}}, {2, {{6, 1}}}, {1, {{1, 1}}}, {1, {{2, 1}}}};
        check(game::lasting_chain(two_rounds).size() == 7, "the first draw chooses one of two rounds for good");
        check(std::ranges::all_of(game::ways_of(two_rounds), [](const game::route_way& way) { return std::abs(way.chance - 0.5) < 1e-9; }), "both rounds count");
        check(game::has_end({{1, {{1, 1}}}, {2}}) && !game::has_end(begins), "a way with an end");
    }

    void a_round_is_a_chain() {
        check_chain(game::chain_of({1, 2, 3}, true), "1: 1 1, 2: 2 1, 3: 0 1", "a round");
        check_chain(game::chain_of({1, 2, 3}, false), "1: 1 1, 2: 2 1, 3:", "a way to an end");
        check_chain(game::chain_of({8}, false), "8:", "it never leaves");
    }

    // it only comes from 2 to 1 before its first round
    void the_first_steps_do_not_change_the_chances() {
        const std::vector<game::route_way> ways = game::ways_of({{2, {{1, 1}}}, {1, {{2, 1}}}, {2, {{3, 1}}}, {3, {{1, 1}}}});
        check(ways.size() == 3 && std::ranges::all_of(ways, [](const game::route_way& way) { return std::abs(way.chance - 1) < 1e-9; }), "the first step counts beside its rounds");
    }

    void the_program_gives_a_chain() {
        const auto draw = [](const std::size_t taken) { return game::way_choice{.area = 5, .command = 50, .draws = {{.place = 40, .cases = {8, 24}, .taken = taken}}}; };
        game::route_chances chances;
        go(chances, 9, {{{.area = 9, .command = 49}, {5}}, {draw(0), {4, 3, 5}}, {draw(1), {4, 2, 5}}, {draw(0), {4, 3, 5}}});
        check(!chances.is_open() && !chances.misses_some(), "all of it is known");
        check_chain(game::lasting_chain(chances.get_chain()), "9: 1 1, 5: 2 1, 4: 3 0.75 4 0.25, 2: 1 1, 3: 1 1", "the draw in 5 shows after 4");
        game::route_chances walking;
        walking.begin();
        walking.come_into(5);
        check(!walking.is_open(), "nothing is drawn yet");
        walking.choose(draw(0));
        walking.come_into(4);
        check(walking.is_open(), "nobody knows yet where the branch ends");
        walking.come_into(5);
        walking.choose(draw(0));
        check(!walking.is_open(), "the same branch again");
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
                    std::map<int, double> out;
                    for (const game::route_way& way : route.ways) {
                        out[way.from] += way.chance;
                    }
                    check(std::ranges::all_of(out | std::views::values, [](const double all_ways) { return std::abs(all_ways - 1) < 1e-9; }), name + " leaves every area somehow");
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
        check(nest_of(108, 11) == 5, "Rathalos sleeps in the nest");
        // these only flee after a hit
        check(nest_of(11205, 1) == 3, "Rathian sleeps in the Old Desert");
        check(nest_of(11007, 20) == 9, "Gypceros sleeps in the Old Swamp");
        // these begin where they sleep, so they have to flee first
        check(nest_of(2, 68) == 7, "Bulldrome sleeps in the Snowy Mountains");
        check(nest_of(3020, 85) == 6, "Emerald Congalala sleeps in the Old Jungle");
    }

    void some_never_sleep(const game::data& game) {
        check(!route_in(game, 1212, 11).nest, "the nest belongs to Rathian when Rathalos comes with it");
        check(!route_in(game, 2202, 53).nest, "Rajang has the program of Blangonga, without its sleep");
    }

    // a byte of the quest gives this crab one of two nests or none
    void a_quest_chooses_the_nest(const game::data& game) {
        const game::creature_route& with_nest = route_in(game, 3111, 67);
        const auto map = std::ranges::find(game.maps, with_nest.map, &game::map_sheet::number);
        check(with_nest.nest && map->areas.at(static_cast<std::size_t>(with_nest.nest->area)).label == 7, "Shogun Ceanataur sleeps in the Swamp");
        check(!route_in(game, 106, 67).nest, "Shogun Ceanataur has no nest in another quest");
    }

    // Areas 6 and 10 are both 16 of 32 cases of a draw on its path, after area 5. The program itself draws only between two paths that are the same.
    void draws_on_a_path_count(const game::data& game) {
        const game::creature_route& route = route_in(game, 11007, 20);
        const auto map = std::ranges::find(game.maps, route.map, &game::map_sheet::number);
        const auto label = [&](const int area) { return map->areas.at(static_cast<std::size_t>(area)).label.value_or(-1); };
        for (const int to : {6, 10}) {
            const auto way = std::ranges::find_if(route.ways, [&](const game::route_way& one) { return label(one.from) == 5 && label(one.to) == to; });
            const double chance = way != route.ways.end() ? way->chance : 0;
            check(std::abs(chance - 0.5) < 1e-9, std::format("Gypceros goes from 5 to {} with {}", to, chance));
        }
    }

    std::vector<int> labels_of(const game::data& game, const game::creature_route& route) {
        const auto map = std::ranges::find(game.maps, route.map, &game::map_sheet::number);
        return route.chain | std::views::transform([&](const game::route_stop& stop) { return map->areas.at(static_cast<std::size_t>(stop.area)).label.value_or(-1); }) | std::ranges::to<std::vector>();
    }

    // its program draws one of three rounds in area 5, and the third has two more draws
    void rathalos_goes_round_in_three_ways(const game::data& game) {
        const game::creature_route& route = route_in(game, 108, 11);
        const std::vector<int> labels = labels_of(game, route);
        const auto five = std::ranges::find(labels, 5) - labels.begin();
        check(std::ranges::count(labels, 5) == 1, "every round comes back to one stop");
        const std::vector<game::route_turn>& turns = route.chain.at(static_cast<std::size_t>(five)).turns;
        check(turns.size() == 2 && labels.at(turns.at(0).to) == 4 && std::abs(turns.at(0).chance - 0.75) < 1e-9 && labels.at(turns.at(1).to) == 6, "two of the rounds begin in area 4");
    }

    void every_chain_closes(const game::data& game) {
        for (const game::creature_route& route : game.routes) {
            const std::string name = std::format("the chain of monster {} on map {}", route.kind, route.map);
            check(!route.chain.empty() && route.chain.size() < 30, std::format("{} has {} stops", name, route.chain.size()));
            check(game::shortest_chain(route.chain).size() == route.chain.size(), std::format("{} cannot be shorter: {}", name, told(route.chain)));
            check(game::has_end(route.chain) != route.returns, name + " ends where its round ends");
            check(std::ranges::all_of(route.chain, [&](const game::route_stop& stop) { return std::ranges::contains(route.areas, stop.area, &game::route_area::area); }), name + " has a place for every stop");
            check(game::ways_of(route.chain) == route.ways, name + " has the chances of the map");
        }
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
    time_is_counted();
    chances_come_from_the_program();
    chances_of_draws_in_draws();
    first_path_counts_only_where_nothing_else_is_known();
    ways_in_turn_are_equal();
    an_unwatched_draw_is_told();
    chances_without_a_return();
    the_same_stops_are_one();
    ways_part_where_it_shows();
    what_it_leaves_for_good_is_left_out();
    a_round_is_a_chain();
    the_first_steps_do_not_change_the_chances();
    the_program_gives_a_chain();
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
            some_never_sleep(game);
            a_quest_chooses_the_nest(game);
            draws_on_a_path_count(game);
            lao_shan_lung_does_not_return(game);
            rathalos_goes_round_in_three_ways(game);
            every_chain_closes(game);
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
