//
// Where the monsters sleep: made up programs, and with the ISO in SETSMITH_ISO those of the game.
//

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <format>
#include <iostream>
#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "game/game_data.h"
#include "game/loaded_module.h"
#include "game/monster_program.h"
#include "game/program_memory.h"
#include "game/sleep_orders.h"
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

    using bytes_of_script = std::vector<int>;

    bytes_of_script operator+(bytes_of_script first, const bytes_of_script& second) {
        first.append_range(second);
        return first;
    }

    constexpr std::uint32_t base = 0x08801A4C; // where an EBOOT begins
    constexpr std::uint32_t group_count = 24;

    std::string word(const std::uint32_t value) {
        std::string out;
        for (int byte = 0; byte < 4; byte++) {
            out.push_back(static_cast<char>(value >> (8 * byte)));
        }
        return out;
    }

    // the scripts by their group and number, without gaps
    game::loaded_module module_with(const std::map<game::script_name, bytes_of_script>& scripts) {
        std::map<std::size_t, std::uint32_t> groups;
        std::uint32_t at = base + 4 * group_count;
        for (const auto& [name, script] : scripts) {
            groups.try_emplace(name.group, at);
            at += 4;
        }
        groups.emplace(group_count - 1, at); // the end of the last one
        std::string out;
        for (std::size_t group = 0; group < group_count; group++) {
            out += word(groups.contains(group) ? groups.at(group) : 0);
        }
        std::string bodies;
        for (const auto& [name, script] : scripts) {
            out += word(at + static_cast<std::uint32_t>(bodies.size()));
            for (const int byte : script) {
                bodies.push_back(static_cast<char>(byte));
            }
            bodies.push_back('\0');
        }
        return game::loaded_module::eboot(out + bodies);
    }

    const bytes_of_script sleep = {0x05, 0, 0x12, 0};
    const bytes_of_script walk = {0x05, 1, 0, 0};
    const bytes_of_script fly = {0x05, 2, 0, 0};
    const bytes_of_script turn = {0x05, 1, 3, 0};

    bytes_of_script aim(const int list, const int number) {
        return {0x06, 2, list, number};
    }

    bytes_of_script in_room(const int room) {
        return {0x0E, 0, 0, room};
    }

    const bytes_of_script elsewhere = {0x0E, 1};
    const bytes_of_script any_room = {0x0E, 2};

    std::vector<game::sleep_order> orders_of(const std::map<game::script_name, bytes_of_script>& scripts, std::map<int, int> known = {}) {
        const game::loaded_module module = module_with(scripts);
        const game::program_answers answers{std::move(known), {0x12}, [](const int kind) { return kind == 41 ? 11 : kind; }, [](const int room) { return room; }};
        return game::sleep_orders(game::monster_program(game::program_memory({&module}), base), answers);
    }

    using orders = std::vector<game::sleep_order>;

    void scripts_are_read() {
        const game::loaded_module module = module_with({{{0, 0}, sleep + bytes_of_script{0x81, 2}}, {{1, 0}, {}}});
        const game::monster_program program(game::program_memory({&module}), base);
        check(program.script({0, 0}) == std::vector<game::program_command>{{0x05, 0, 0x12, 0}, {0x81, 2}, {0}}, "a script ends with its 0");
        check(program.script({0, 1}).empty() && program.script({3, 0}).empty(), "a group ends where the next one begins");
        check(game::called_by({0x82, 7, 3}) == game::script_name{22, 3} && !game::called_by({0x05, 0, 0x12, 0}), "a call names its script");
        const game::loaded_module broken = module_with({{{0, 0}, {0xF0}}});
        check(game::monster_program(game::program_memory({&broken}), base).script({0, 0}).empty(), "what has an unknown command is no script");
    }

    void it_sleeps_in_the_room_of_the_program() {
        check(orders_of({{{0, 0}, walk}}).empty(), "no order, no sleep");
        check(orders_of({{{0, 0}, sleep}}) == orders{{std::nullopt, std::nullopt}}, "it sleeps wherever it is");
        check(orders_of({{{0, 0}, in_room(40) + sleep + elsewhere + walk + any_room}}) == orders{{40, std::nullopt}}, "it sleeps in the room of the branch");
        check(orders_of({{{0, 0}, bytes_of_script{0x82, 0, 1}}, {{15, 0}, {}}, {{15, 1}, in_room(40) + sleep + any_room}}) == orders{{40, std::nullopt}}, "a called script counts");
        const bytes_of_script rooms = bytes_of_script{0x15, 0, 2, 0x15, 1, 0, 40} + walk + bytes_of_script{0x15, 1, 0, 41} + sleep + bytes_of_script{0x15, 3};
        check(orders_of({{{0, 0}, rooms}}) == orders{{41, std::nullopt}}, "a list of rooms has a branch for each");
        check(orders_of({{{0, 0}, in_room(40) + in_room(41) + sleep + any_room + any_room}}).empty(), "it is in one room at a time");
    }

    void a_question_has_its_answer() {
        const bytes_of_script by_need = bytes_of_script{0x1D, 0, 2, 0x1D, 1, 1} + in_room(40) + sleep + any_room + bytes_of_script{0x1D, 1, 3} + in_room(41) + sleep + any_room + bytes_of_script{0x1D, 3};
        check(orders_of({{{0, 0}, by_need}}, {{0x1D, 3}}) == orders{{41, std::nullopt}}, "only the branch of the answer");
        check(orders_of({{{0, 0}, by_need}}).size() == 2, "both branches of an open question");
        const bytes_of_script by_kind = bytes_of_script{0x2C, 0, 1, 0x2C, 1, 11} + sleep + bytes_of_script{0x2C, 2} + walk + bytes_of_script{0x2C, 3};
        check(orders_of({{{0, 0}, by_kind}}, {{0x2C, 41}}).size() == 1 && orders_of({{{0, 0}, by_kind}}, {{0x2C, 1}}).empty(), "a kind answers for its family");
        const bytes_of_script otherwise = bytes_of_script{0x2C, 0, 1, 0x2C, 1, 11} + walk + bytes_of_script{0x2C, 2} + sleep + bytes_of_script{0x2C, 3};
        check(orders_of({{{0, 0}, otherwise}}, {{0x2C, 41}}).empty() && orders_of({{{0, 0}, otherwise}}, {{0x2C, 1}}).size() == 1, "the last branch is for the others");
        check(orders_of({{{0, 0}, bytes_of_script{0x1B, 0, 1} + walk + bytes_of_script{0x1B, 1} + sleep + bytes_of_script{0x1B, 2}}}).empty(), "what it does without fleeing does not count");
    }

    void the_bed_is_where_it_goes_last() {
        const auto bed_of = [](const bytes_of_script& before) { return orders_of({{{0, 0}, in_room(40) + before + sleep + any_room}, {{9, 0}, walk}}).at(0).bed; };
        check(bed_of(aim(1, 0) + fly + aim(1, 1) + turn) == game::program_point{1, 0}, "it only looks at the second place");
        check(bed_of(aim(1, 0) + walk + aim(1, 4) + walk) == game::program_point{1, 4}, "it goes on to the second place");
        check(bed_of(aim(1, 2) + bytes_of_script{0x16, 0}) == game::program_point{1, 2}, "a called script walks there");
        check(bed_of({0x0F, 1, 3, 0x15, 0, 1}) == game::program_point{1, 2}, "the last of three places");
    }

    const game::creature_route& route_in(const game::data& game, const int quest, const int kind) {
        const auto found = std::ranges::find(game.quests, quest, &game::quest::id);
        const auto one = std::ranges::find(found->creatures, kind, &game::quest_creature::kind);
        return game.routes.at(one->route.value());
    }

    void nests_are_where_hunters_know_them(const game::data& game) {
        const auto sleeps_in = [&](const int quest, const int kind, const int label, const std::string& what) {
            const game::creature_route& route = route_in(game, quest, kind);
            const auto map = std::ranges::find(game.maps, route.map, &game::map_sheet::number);
            const int found = route.nest ? map->areas.at(static_cast<std::size_t>(route.nest->area)).label.value_or(-1) : -1;
            check(route.sleeps && found == label, std::format("{}, not in {}", what, found));
        };
        sleeps_in(101, 15, 3, "Khezu sleeps in the cave of the Snowy Mountains");
        sleeps_in(1201, 75, 3, "Tigrex sleeps in the cave of the Snowy Mountains");
        sleeps_in(108, 11, 5, "Rathalos sleeps in the nest");
        sleeps_in(11205, 1, 3, "Rathian sleeps in the Old Desert");
        sleeps_in(2, 68, 7, "Bulldrome sleeps in the Snowy Mountains");
        sleeps_in(3020, 85, 6, "Emerald Congalala sleeps in the Old Jungle");
    }

    void some_never_sleep(const game::data& game) {
        check(!route_in(game, 1212, 11).sleeps, "Rathalos cannot come to the nest when it comes with Rathian");
        check(!route_in(game, 2202, 53).sleeps, "Rajang has the program of Blangonga, without its sleep");
        check(std::ranges::none_of(game.routes, [](const game::creature_route& one) { return one.sleeps && (one.kind == 14 || one.kind == 17 || one.kind == 21); }), "Diablos, Gravios and Plesioth never sleep");
    }

    // its program for this map does not ask for the room
    void gypceros_sleeps_wherever_it_is(const game::data& game) {
        const game::creature_route& route = route_in(game, 11007, 20);
        check(route.sleeps && !route.nest, "Gypceros sleeps anywhere in the Old Swamp");
    }

    // a byte of the quest gives this crab one of two nests or none
    void a_quest_chooses_the_nest(const game::data& game) {
        const game::creature_route& with_nest = route_in(game, 3111, 67);
        const auto map = std::ranges::find(game.maps, with_nest.map, &game::map_sheet::number);
        check(with_nest.nest && map->areas.at(static_cast<std::size_t>(with_nest.nest->area)).label == 7, "Shogun Ceanataur sleeps in the Swamp");
        check(!route_in(game, 106, 67).sleeps, "Shogun Ceanataur has no nest in another quest");
    }

    // where they lay when the code of the game was run with them
    void beds_are_where_they_lay(const game::data& game) {
        const auto lies_at = [&](const int quest, const int kind, const double x, const double y) {
            const auto& nest = route_in(game, quest, kind).nest;
            check(nest && std::hypot(nest->spot.x - x, nest->spot.y - y) < 1, std::format("the bed of monster {} at {:.1f}, {:.1f}", kind, nest ? nest->spot.x : 0, nest ? nest->spot.y : 0));
        };
        lies_at(108, 11, 90.4, 86.6);
        lies_at(2, 68, 48.2, 42.2);
        lies_at(1201, 75, 46.8, 88.2);
        lies_at(3020, 85, 33.9, 132.3);
    }

    void every_nest_is_on_its_map(const game::data& game) {
        for (const game::creature_route& route : game.routes) {
            const auto map = std::ranges::find(game.maps, route.map, &game::map_sheet::number);
            const std::string name = std::format("the nest of monster {} on map {}", route.kind, route.map);
            check(route.sleeps || !route.nest, name + " is for one that sleeps");
            const double width = map->two_floors ? 320 : 160;
            check(!route.nest || (route.nest->area < static_cast<int>(map->areas.size()) && route.nest->spot.x > 0 && route.nest->spot.x < width && route.nest->spot.y > 0 && route.nest->spot.y < 160), name + " is on the picture");
        }
    }
}

int main() {
    scripts_are_read();
    it_sleeps_in_the_room_of_the_program();
    a_question_has_its_answer();
    the_bed_is_where_it_goes_last();
    const char* const path = std::getenv("SETSMITH_ISO");
    const bool has_game = path != nullptr && std::filesystem::is_regular_file(path);
    if (has_game) {
        try {
            const game::data game = game::read_tables(iso::iso_image(path));
            nests_are_where_hunters_know_them(game);
            some_never_sleep(game);
            gypceros_sleeps_wherever_it_is(game);
            a_quest_chooses_the_nest(game);
            beds_are_where_they_lay(game);
            every_nest_is_on_its_map(game);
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
