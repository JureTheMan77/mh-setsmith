//
// The damage against a monster: made up numbers first, then the game data in SETSMITH_DB with --game.
//

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <format>
#include <functional>
#include <iostream>
#include <map>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "damage/attacker.h"
#include "damage/best_cycle.h"
#include "damage/blade_chain.h"
#include "damage/five_minutes.h"
#include "damage/hit.h"
#include "damage/move_book.h"
#include "damage/swing.h"
#include "damage/target.h"
#include "damage/threshold_ids.h"
#include "search_session/loaded_game.h"

namespace {
    using data_structures::weapon_class;
    using user_data::attacker;
    using user_data::attribute_value;
    using user_data::damage_source;
    using user_data::move_book;
    using user_data::swing;
    using user_data::target_part;
    using user_data::weapon_attribute;
    namespace ids = user_data::threshold_ids;

    constexpr int skipped = 77;
    constexpr int red = 0;
    constexpr int yellow = 2;
    constexpr int green = 3;
    constexpr int blue = 4;
    constexpr int white = 5;

    int checks = 0;
    int failures = 0;

    void check(const bool ok, const std::string& what) {
        checks++;
        if (!ok) {
            failures++;
            std::cout << "FAIL " << what << "\n";
        }
    }

    void near(const double found, const double expected, const double tolerance, const std::string& what) {
        check(std::abs(found - expected) <= tolerance, std::format("{}: {} instead of {}", what, found, expected));
    }

    bool throws(const std::function<void()>& work) {
        try {
            work();
        }
        catch (const std::out_of_range&) {
            return true;
        }
        return false;
    }

    // the numbers of the game a hit needs
    move_book small_book() {
        std::map<std::string, double, std::less<>> values = {{"critical.better", 1.25}, {"critical.worse", 0.75}, {"hit.bounce", 0.25}, {"hit.good", 0.45}, {"dual_blades.element", 0.7F}};
        const std::vector<double> attack = {0.5, 0.75, 1.0, 1.125, 1.25, 1.3F, 1.5};
        const std::vector<double> element = {0.25, 0.5, 0.75, 1.0, 1.0625, 1.125, 1.2F};
        for (std::size_t colour = 0; colour < attack.size(); colour++) {
            values.emplace(std::format("sharpness.attack.{}", colour), attack.at(colour));
            values.emplace(std::format("sharpness.element.{}", colour), element.at(colour));
        }
        return {std::move(values),
                {{weapon_class::great_sword, {100, 0}}, {weapon_class::hammer, {0, 100}}, {weapon_class::lance, {100, 72}}, {weapon_class::dual_blades, {100, 0}}},
                {}};
    }

    attacker great_sword(const int affinity = 0, std::vector<attribute_value> attributes = {}, std::set<int> thresholds = {}) {
        return {weapon_class::great_sword, 200, affinity, std::move(attributes), std::nullopt, std::move(thresholds)};
    }

    target_part flesh(const int cut, const int impact = 0, const int fire = 0) {
        return {cut, impact, 0, fire, 0, 0, 0, 0};
    }

    double damage_of(const attacker& weapon, const target_part& part, const swing& one, const int colour) {
        return user_data::hit_damage(weapon, part, one, colour, small_book()).get_total();
    }

    void one_hit() {
        near(damage_of(great_sword(), flesh(45), swing(36), yellow), 32, 0, "36 of 200 at 45 percent is 32.4, cut to 32");
        near(damage_of(great_sword(0, {{weapon_attribute::fire, 30}}), flesh(45, 0, 20), swing(36), green), 36 + 6, 0, "36.45 cut to 36 and 6 of the fire");
        near(damage_of(great_sword(0, {{weapon_attribute::fire, 30}}), flesh(45, 0, 20), swing(36), yellow), 32 + 4, 0, "yellow gives 4.5 of the fire, cut to 4");
        near(damage_of(great_sword(), flesh(0), swing(36), yellow), 1, 0, "a part that lets nothing through still takes 1");
        near(damage_of(great_sword(0, {{weapon_attribute::poison, 30}}), flesh(45), swing(36), yellow), 32, 0, "a status does no damage");
        near(damage_of(great_sword(), flesh(45), swing(110, 130), yellow), 128, 0, "the third charge counts 130 percent of the cut, 128.7");
        const attacker lance(weapon_class::lance, 200, 0, {}, std::nullopt, {});
        near(damage_of(lance, flesh(20, 50), swing(20), yellow), 14, 0, "a lance uses 72 percent of the impact when that is more, 14.4");
    }

    void critical_hits() {
        // the power is cut after the critical, 13 * 1.25 is 16
        near(damage_of(great_sword(100), flesh(100), swing(13), yellow), 32, 0, "every hit critical");
        near(damage_of(great_sword(50), flesh(100), swing(13), yellow), 29, 1e-9, "every other hit critical");
        near(damage_of(great_sword(-100), flesh(100), swing(13), yellow), 18, 0, "13 * 0.75 is 9");
        near(damage_of(great_sword(100), flesh(100), swing(13), red), 13, 0, "no critical hits with red");
        near(damage_of(great_sword(20), flesh(100), swing(40), blue), 0.75 * 100 + 0.25 * 125, 1e-9, "blue adds 5 to the affinity");
        near(damage_of(great_sword(20), flesh(100), swing(40), white), 0.7 * 104 + 0.3 * 130, 1e-9, "white adds 10");
        near(damage_of(great_sword(0), flesh(100), swing(40), white), 104, 1e-9, "nothing to an affinity of 0");
        near(damage_of(great_sword(-30), flesh(100), swing(13, 100, 1, 0, true), yellow), 32, 0, "a drawn slash with Art of Unsheathing is always critical");
    }

    void two_swords() {
        const attacker both(weapon_class::dual_blades, 100, 0, {{weapon_attribute::fire, 30}, {weapon_attribute::ice, 20}}, std::nullopt, {});
        const target_part part(100, 0, 0, 50, 0, 25, 0, 0);
        near(damage_of(both, part, swing(10), green), 11 + (15 + 5) / 2.0, 1e-9, "each sword does every other hit");
        // 30 * 0.7 is 21 and 20 * 0.7 is 14, then 14.7 and 9.8
        near(damage_of(both, part, swing(10, 100, 1, 1), green), 11 + (10 + 3) / 2.0, 1e-9, "the element is cut and rounded down");
        near(damage_of(both, part, swing(10, 100, 1, 2), green), 11 + (7 + 2) / 2.0, 1e-9, "twice in the demon dance");
        // 13 * 1.35 is 17, with green 19
        near(damage_of(both, part, swing(13, 100, 1.35F), green), 19 + 10, 1e-9, "the demon mode cuts the power");
    }

    void hard_parts() {
        const move_book book = small_book();
        const auto effect = [&](const int cut) { return user_data::effect_of(great_sword(), flesh(cut), swing(36), yellow, book); };
        near(effect(25), 0.25, 0, "effect");
        check(user_data::bounces(great_sword(), effect(25), book), "0.25 bounces");
        check(!user_data::bounces(great_sword(), effect(26), book), "0.26 does not");
        check(!user_data::bounces(great_sword(0, {}, {ids::esp}), effect(5), book), "nothing bounces with ESP");
    }

    void parts_add_up() {
        const attacker weapon = great_sword(20, {{weapon_attribute::fire, 30}});
        const user_data::damage_split split = user_data::hit_damage(weapon, flesh(100, 0, 20), swing(40), white, small_book());
        near(split.get(damage_source::attack), 80, 0, "without the blade");
        near(split.get(damage_source::sharpness), 24, 0, "the white blade");
        near(split.get(damage_source::critical_hits), 0.3 * 26, 1e-9, "critical hits");
        near(split.get(damage_source::element), 6, 0, "30 * 1.125 * 0.2 is 6.75");
        near(split.get_total(), 80 + 24 + 7.8 + 6, 1e-9, "all of it");
    }

    void unknown_names() {
        check(throws([] { static_cast<void>(small_book().get("nothing")); }), "an unknown value is refused");
        check(throws([] { static_cast<void>(small_book().moves_of(weapon_class::bow)); }), "a class without moves is refused");
        check(throws([] { static_cast<void>(small_book().factor_of(weapon_class::bow)); }), "a class without factors is refused");
        const user_data::target nothing = user_data::target::none();
        check(nothing.get_name().empty() && nothing.get_parts() == std::vector{target_part(100, 100, 100, 0, 0, 0, 0, 0)} && !nothing.get_poison(), "no monster lets everything through");
    }

    void data_of_the_game(const user_data::loaded_game& game) {
        const move_book& book = game.get_moves();
        near(book.get("sharpness.attack", white), 1.3F, 0, "a value of the game");
        check(game.get_monsters().size() == 58, "the monsters");
        const std::vector<user_data::target>& monsters = game.get_monsters();
        const auto found = std::ranges::find(monsters, std::string("Rathian"), &user_data::target::get_name);
        check(found != monsters.end() && found->get_parts().size() == 7 && found->get_parts().front() == target_part(80, 70, 60, 0, 15, 15, 20, 35), "the parts of Rathian");
        check(found != monsters.end() && found->get_poison() && found->get_poison()->get_threshold() == 200 && found->get_poison()->get_growth() == 75, "the poison of Rathian");
        check(std::ranges::is_sorted(monsters, {}, &user_data::target::get_name), "the monsters are in the order of the alphabet");
        const auto immune = std::ranges::find(monsters, std::string("Lao-Shan Lung"), &user_data::target::get_name);
        check(immune != monsters.end() && !immune->get_poison(), "nothing poisons Lao-Shan Lung");
        const std::vector<user_data::weapon_move>& slashes = book.moves_of(weapon_class::great_sword);
        const auto slash = std::ranges::find(slashes, std::string("slash_3"), &user_data::weapon_move::get_name);
        check(slash != slashes.end() && slash->get_label() == "Charged Slash III" && slash->get_hits().size() == 1 && slash->get_hits().front().get_power() == 110, "a move with its hit");
        const auto back = slash->get_next().empty() ? slashes.end() : std::ranges::find(slash->get_next(), 50, &user_data::move_next::get_at) == slash->get_next().end() ? slashes.end() : slash;
        check(back != slashes.end(), "what follows it");
        check(slashes.at(slash->get_next().back().get_to()).get_name() == "idle", "the next move by its place");
        check(book.factor_of(weapon_class::lance).get_impact() == 72, "the factors of a class");
        near(book.get("sharpen.length"), 362, 0, "the length of the sharpening");
    }

    user_data::move_edge step(const std::size_t from, const std::size_t to, const double frames, const double damage, const double wear = 0) {
        user_data::damage_split split;
        split.add(damage_source::attack, damage);
        return {from, to, frames, split, wear};
    }

    void best_of_two_circles() {
        // 0 > 1 > 0 gives 10 in 5 frames, 0 > 2 > 0 gives 30 in 20
        const std::vector<user_data::move_edge> steps = {step(0, 2, 10, 30), step(2, 0, 10, 0), step(0, 1, 5, 10, 4), step(1, 0, 0, 0), step(1, 3, 1, 100)};
        check(user_data::best_cycle(steps) == std::vector<std::size_t>{2, 3}, "the faster circle, not the dead end");
        check(user_data::best_cycle(steps, 5) == std::vector<std::size_t>{0, 1}, "wear makes the faster one slower");
        check(!user_data::best_cycle({step(0, 1, 5, 10), step(1, 2, 5, 10)}), "no circle");
        check(!user_data::best_cycle({}), "nothing at all");
        check(user_data::best_cycle({step(0, 0, 5, 1), step(1, 1, 5, 2)}) == std::vector<std::size_t>{1}, "circles that do not meet");
        check(user_data::best_cycle({step(0, 1, 5, 0), step(1, 0, 5, 0)}).has_value(), "a circle without damage is still one");
    }

    // against the calculation in krog.py, which finds the circle in another way from the same rows
    void chains_of_the_game(const move_book& book) {
        using enum weapon_class;
        struct expected {
            weapon_class kind;
            int part;
            int element;
            bool esp;
            bool focus;
            double rate;
        };
        const std::vector<expected> all = {
            {great_sword, 20, 0, false, false, 0.59375}, {great_sword, 20, 0, false, true, 0.59375}, {great_sword, 20, 30, false, false, 0.75000},
            {great_sword, 20, 30, false, true, 0.75000}, {great_sword, 20, 0, true, false, 0.47973}, {great_sword, 20, 0, true, true, 0.53788},
            {great_sword, 20, 30, true, false, 0.55263}, {great_sword, 20, 30, true, true, 0.61364}, {great_sword, 60, 0, false, false, 1.36306},
            {great_sword, 60, 0, false, true, 1.51773}, {great_sword, 60, 30, false, false, 1.42675}, {great_sword, 60, 30, false, true, 1.58865},
            {great_sword, 60, 0, true, false, 1.36306}, {great_sword, 60, 0, true, true, 1.51773}, {great_sword, 60, 30, true, false, 1.42675},
            {great_sword, 60, 30, true, true, 1.58865}, {great_sword, 120, 0, false, false, 2.55357}, {great_sword, 120, 0, false, true, 2.82237},
            {great_sword, 120, 30, false, false, 2.61310}, {great_sword, 120, 30, false, true, 2.88816}, {great_sword, 120, 0, true, false, 2.55357},
            {great_sword, 120, 0, true, true, 2.82237}, {great_sword, 120, 30, true, false, 2.61310}, {great_sword, 120, 30, true, true, 2.88816},
            {hammer, 20, 0, false, false, 0.66667}, {hammer, 20, 30, false, false, 0.85185}, {hammer, 20, 0, true, false, 0.46258},
            {hammer, 20, 30, true, false, 0.56463}, {hammer, 60, 0, false, false, 1.32818}, {hammer, 60, 30, false, false, 1.42489},
            {hammer, 60, 0, true, false, 1.32818}, {hammer, 60, 30, true, false, 1.42489}, {hammer, 120, 0, false, false, 2.49697},
            {hammer, 120, 30, false, false, 2.58788}, {hammer, 120, 0, true, false, 2.49697}, {hammer, 120, 30, true, false, 2.58788},
            {lance, 20, 0, false, false, 0.32143}, {lance, 20, 30, false, false, 0.50000}, {lance, 20, 0, true, false, 0.50000},
            {lance, 20, 30, true, false, 0.72059}, {lance, 60, 0, false, false, 1.38965}, {lance, 60, 30, false, false, 1.59401},
            {lance, 60, 0, true, false, 1.38965}, {lance, 60, 30, true, false, 1.59401}, {lance, 120, 0, false, false, 2.57500},
            {lance, 120, 30, false, false, 2.76250}, {lance, 120, 0, true, false, 2.57500}, {lance, 120, 30, true, false, 2.76250},
            {sword_and_shield, 20, 0, false, false, 0.23810}, {sword_and_shield, 20, 30, false, false, 0.35714}, {sword_and_shield, 20, 0, true, false, 0.33784},
            {sword_and_shield, 20, 30, true, false, 0.60870}, {sword_and_shield, 60, 0, false, false, 0.99754}, {sword_and_shield, 60, 30, false, false, 1.24384},
            {sword_and_shield, 60, 0, true, false, 0.99754}, {sword_and_shield, 60, 30, true, false, 1.24384}, {sword_and_shield, 120, 0, false, false, 1.82222},
            {sword_and_shield, 120, 30, false, false, 2.04444}, {sword_and_shield, 120, 0, true, false, 1.82222}, {sword_and_shield, 120, 30, true, false, 2.04444},
            {hunting_horn, 20, 0, false, false, 0.32258}, {hunting_horn, 20, 30, false, false, 0.48387}, {hunting_horn, 20, 0, true, false, 0.30864},
            {hunting_horn, 20, 30, true, false, 0.46087}, {hunting_horn, 60, 0, false, false, 0.86806}, {hunting_horn, 60, 30, false, false, 0.98380},
            {hunting_horn, 60, 0, true, false, 0.86806}, {hunting_horn, 60, 30, true, false, 0.98380}, {hunting_horn, 120, 0, false, false, 1.62366},
            {hunting_horn, 120, 30, false, false, 1.73118}, {hunting_horn, 120, 0, true, false, 1.62366}, {hunting_horn, 120, 30, true, false, 1.73118}
        };
        for (const expected& one : all) {
            std::set<int> thresholds;
            if (one.esp) {
                thresholds.insert(ids::esp);
            }
            if (one.focus) {
                thresholds.insert(ids::focus);
            }
            const attacker weapon(one.kind, 200, 0, {{weapon_attribute::fire, one.element}}, std::nullopt, thresholds);
            const user_data::chain found = user_data::blade_chain(weapon, {one.part, one.part, 0, 25, 0, 0, 0, 0}, yellow, book);
            near(found.get_damage().get_total() / found.get_frames(), one.rate, one.rate / 1000,
                 std::format("class {} on {} with element {}{}{}", static_cast<int>(one.kind), one.part, one.element, one.esp ? ", ESP" : "", one.focus ? ", Focus" : ""));
        }
    }

    user_data::damage_result fight(const user_data::loaded_game& game, const std::string& weapon, const int cut, const std::set<int>& thresholds = {}) {
        const user_data::weapon_stats& stats = game.weapon_stats_of(game.get_weapons().find(weapon)->get_id());
        return user_data::five_minutes({stats.get_class(), stats.get_attack(), stats.get_affinity(), stats.get_attributes(), stats.get_sharpness(), thresholds},
                                       {"", {{cut, cut, 0, 0, 0, 0, 0, 0}, {cut / 2, cut / 2, 0, 0, 0, 0, 0, 0}}, std::nullopt}, game.get_moves());
    }

    void sharpening(const user_data::loaded_game& game) {
        const user_data::damage_result rusted = fight(game, "Rusted Sword", 100);
        check(rusted.get_sharpenings() == 0 && rusted.get_total() > 0, "a blade with nothing but red is not sharpened");
        const auto blade = [&](const int length, const std::set<int>& thresholds = {}, const int cut = 60) {
            const int lower = user_data::weapon_sharpness::length_at(6) - length;
            return user_data::five_minutes({weapon_class::sword_and_shield, 200, 0, {}, user_data::weapon_sharpness(6, {50, 60, 70, lower, 450, 450, 450}), thresholds},
                                           {"", {{cut, cut, 0, 0, 0, 0, 0, 0}}, std::nullopt}, game.get_moves());
        };
        const user_data::damage_result little = blade(10);
        const user_data::damage_result much = blade(200);
        check(little.get_sharpenings() > much.get_sharpenings() && much.get_sharpenings() > 0, "less of the best colour needs more sharpening");
        check(little.get_total() < much.get_total(), "and does less");
        check(blade(10, {ids::fast_sharpening}).get_total() > little.get_total(), "Sharpening Skl Inc saves time");
        check(blade(200, {ids::sharp_sword}).get_total() > much.get_total(), "Sharp Sword wears the blade less");
        check(blade(200, {}, 15).is_bouncing() && !blade(200, {ids::esp}, 15).is_bouncing() && !much.is_bouncing(), "a hard part stops the blade");
        check(blade(200, {ids::esp}, 15).get_total() > blade(200, {}, 15).get_total(), "ESP goes on through a hard part");
        check(much.get_part() == 0, "the part that takes the most");
        // a hundredth of a colour more never does less
        check(blade(450).get_sharpenings() < much.get_sharpenings(), "a long bar needs the fewest");
    }

    void drawn_slashes(const user_data::loaded_game& game) {
        const auto slashes = [&](const int affinity, const std::set<int>& thresholds) {
            return user_data::five_minutes({weapon_class::great_sword, 200, affinity, {}, user_data::weapon_sharpness(6, {50, 60, 70, 80, 450, 450, 450}), thresholds},
                                           {"", {{60, 60, 0, 0, 0, 0, 0, 0}}, std::nullopt}, game.get_moves());
        };
        check(slashes(0, {ids::art_of_unsheathing}).get_total() == slashes(0, {}).get_total(), "putting the sword away costs more than a sure critical hit gives");
        const user_data::damage_result drawn = slashes(-100, {ids::art_of_unsheathing});
        check(drawn.get_total() > slashes(-100, {}).get_total(), "but not with a bad affinity");
        check(drawn.get_moves() == std::vector<std::string>{"Sheathe", "Charged Slash III", "Dodge"}, "every slash is drawn then");
    }

    int finish() {
        std::cout << checks - failures << "/" << checks << " checks passed\n";
        return failures > 0 ? 1 : 0;
    }
}

int main(const int argc, char** argv) {
    try {
        if (argc > 1 && std::string_view(argv[1]) == "--game") {
            const char* file = std::getenv("SETSMITH_DB");
            if (file == nullptr || !std::filesystem::exists(file)) {
                std::cout << "SETSMITH_DB names no game data\n";
                return skipped;
            }
            const user_data::loaded_game game = user_data::loaded_game::load(file);
            data_of_the_game(game);
            chains_of_the_game(game.get_moves());
            sharpening(game);
            drawn_slashes(game);
            return finish();
        }
        one_hit();
        critical_hits();
        two_swords();
        hard_parts();
        parts_add_up();
        unknown_names();
        best_of_two_circles();
        return finish();
    }
    catch (const std::exception& error) {
        std::cout << "FAIL " << error.what() << "\n";
        return 1;
    }
}
