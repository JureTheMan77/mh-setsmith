//
// The damage against a monster: made up numbers first, then the game data in SETSMITH_DB with --game.
//

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <format>
#include <functional>
#include <iostream>
#include <map>
#include <optional>
#include <random>
#include <ranges>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include "damage/added_shots.h"
#include "damage/aim_search.h"
#include "damage/aim_ways.h"
#include "damage/low_health.h"
#include "damage/shot_rules.h"
#include "damage/blade_rates.h"
#include "damage/blade_search.h"
#include "damage/bomb_landing.h"
#include "damage/bow_shots.h"
#include "damage/shell_deviation.h"
#include "damage/shared_work.h"
#include "damage/shell_search.h"
#include "damage/shot_chance.h"
#include "damage/shot_flight.h"
#include "damage/attack_answer.h"
#include "damage/attack_contact.h"
#include "damage/attacker.h"
#include "damage/best_cycle.h"
#include "damage/best_shares.h"
#include "damage/blade_chain.h"
#include "damage/blade_fight.h"
#include "damage/blade_plans.h"
#include "damage/blade_steps.h"
#include "damage/blade_wear.h"
#include "damage/class_plan.h"
#include "damage/damage_parts.h"
#include "damage/five_minutes.h"
#include "damage/flying_shot.h"
#include "damage/gauge_mix.h"
#include "damage/hit.h"
#include "damage/move_book.h"
#include "damage/low_health.h"
#include "damage/named_moves.h"
#include "damage/poison.h"
#include "damage/recital.h"
#include "damage/shot_damage.h"
#include "damage/song_effects.h"
#include "damage/song_plan.h"
#include "damage/swing.h"
#include "damage/target.h"
#include "damage/usual_hits.h"
#include "damage/mixed_fight.h"
#include "damage/shot_reach.h"
#include "damage/fight_course.h"
#include "damage/status_counter.h"
#include "damage/strongest_hit.h"
#include "damage/target_choice.h"
#include "damage/threshold_ids.h"
#include "damage/whetstone_stop.h"
#include "search_session/loaded_game.h"
#include "search_session/playable_songs.h"
#include "search_session/weapon_damage.h"
#include "search_session/weapon_in_set.h"
#include "search_session/weapon_words.h"
#include "support/test_choice.h"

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
            values.emplace(std::format("sharpness.badly_timed.{}", colour), colour < green ? 0.5 : 1);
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
        const swing badly_timed(36, 100, 1, 0, false, false);
        near(damage_of(great_sword(0, {{weapon_attribute::fire, 30}}), flesh(45, 0, 20), badly_timed, yellow), 16 + 4, 0, "a badly timed hit does half with yellow, the fire stays");
        near(damage_of(great_sword(), flesh(45), badly_timed, green), 36, 0, "and all of it from green on");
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

    // by hand from 0x09A63168 and 0x09C3E448
    void wear_of_a_blade() {
        const auto sword = [](std::set<int> thresholds) { return great_sword(0, {}, std::move(thresholds)); };
        const std::vector<std::array<int, 4>> amounts = {{1, 1, 1, 2}, {2, 2, 1, 4}, {3, 3, 1, 6}, {4, 4, 2, 8}, {7, 7, 3, 14}, {20, 20, 10, 40}};
        for (const auto& [amount, plain, sharp, blunt] : amounts) {
            check(user_data::worn(sword({}), amount) == plain && user_data::worn(sword({ids::sharp_sword}), amount) == sharp && user_data::worn(sword({ids::blunt}), amount) == blunt, std::format("a wear of {}", amount));
        }
        const move_book book({{"hit.bounce", 0.25}, {"sharpness.hit", -1}, {"sharpness.bounce", -2}, {"sharpen.restored", 150}}, {}, {});
        const auto wear = [&](std::set<int> thresholds, const double effect) { return user_data::wear_of_hit(sword(std::move(thresholds)), effect, book); };
        check(wear({}, 0.6) == 1 && wear({}, 0.25) == 2, "a hit and one that bounces");
        check(wear({ids::sharp_sword}, 0.6) == 0.5 && wear({ids::sharp_sword}, 0.25) == 1, "Sharp Sword spares every other hit and halves the bounce");
        check(wear({ids::blunt}, 0.6) == 2 && wear({ids::blunt}, 0.25) == 4, "Blunt doubles both");
        check(user_data::restored_by_whetstone(sword({}), book) == 150 && user_data::restored_by_whetstone(sword({ids::weak_sharpening}), book) == 75, "Sharpening Skl Half brings back half");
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
        near(book.get("bowgun.barrel_speed"), user_data::bowgun_stats::barrel_speed, 1e-6, "Long Barrel and Power Barrel");
        for (const auto& [kind, name, barrel] : {std::tuple(weapon_class::light_bowgun, std::string("light"), data_structures::bowgun_attachment::long_barrel), std::tuple(weapon_class::heavy_bowgun, std::string("heavy"), data_structures::bowgun_attachment::power_barrel)}) {
            const user_data::weapon_stats& gun = game.weapon_stats_of(std::ranges::find(game.get_weapons().get_weapons(), kind, &data_structures::weapon::get_class)->get_id());
            const auto speed = [&](const std::set<data_structures::bowgun_attachment>& attached) { return user_data::attacker_with(gun, {}, data_structures::bowgun_state(0, attached)).get_gun()->get_shot_speed(); };
            near(speed({barrel}), gun.get_bowgun()->get_shot_speed() + user_data::bowgun_stats::barrel_speed, 1e-9, "a barrel makes the shots faster, " + name);
            near(speed({kind == weapon_class::light_bowgun ? data_structures::bowgun_attachment::silencer : data_structures::bowgun_attachment::shield}), gun.get_bowgun()->get_shot_speed(), 1e-9, "the other attachment does not, " + name);
        }
        near(book.get("low_health.attack"), user_data::low_health_attack, 1e-6, "Adrenaline +2");
        near(2 * book.get("shot.bounce"), user_data::shot_rules::thrown_back, 1e-6, "a bounce");
        near(book.get("shot.quiet"), user_data::shot_rules::quiet_after_bounce, 0, "after a bounce");
        near(book.get("pellet.every") + 1, user_data::shot_rules::swell_every, 0, "how often Pellet S swells");
        near(book.get("bowgun.barrel_fall"), user_data::bowgun_stats::barrel_fall, 1e-6, "a barrel lets shots fall less");
        near(book.get("bowgun.barrel_sway"), user_data::bowgun_stats::barrel_sway, 1e-6, "and sway less");
        near(book.get("precision.fall_down"), user_data::deviation_rules::fall_down, 1e-6, "Shell Deviation Down, the fall");
        near(book.get("precision.sway_down"), user_data::deviation_rules::sway_down, 1e-6, "Shell Deviation Down, the sway");
        near(book.get("precision.fall_up"), user_data::deviation_rules::fall_up, 1e-6, "Shell Deviation Up, the fall");
        near(book.get("precision.sway_up"), user_data::deviation_rules::sway_up, 1e-6, "Shell Deviation Up, the sway");
        near(book.get("shot.sway_until"), user_data::shot_rules::sway_until, 0, "how long shots sway");
        near(book.get("shot.sway_below"), user_data::shot_rules::sway_below, 0, "how often they sway");
        near(book.get("shot.chance.lift"), user_data::shot_rules::lift_step, 0, "the chance of the lift");
        near(book.get("shot.chance.sway"), user_data::shot_rules::sway_step, 0, "the chance to sway");
        near(book.get("shot.chance.side"), user_data::shot_rules::side_step, 0, "the chance of the side");
        for (const user_data::ammo& one : book.get_shots().get_kinds()) {
            // the game leaves both out for Pellet S, whatever its record says
            const bool straight = one.get_flight().get_kind() == user_data::flight_kind::bursts;
            const user_data::flight_drift& drift = one.get_flight().get_drift();
            check((drift.get_sway() == 0) == straight && (drift.get_lift() == 0) == straight && drift.get_fall(0) > 0 && drift.is_turning(), "what pulls at " + one.get_name());
        }
        check(game.get_monsters().size() == 59, "the monsters");
        const std::vector<user_data::target>& monsters = game.get_monsters();
        const auto found = std::ranges::find(monsters, std::string("Rathian"), &user_data::target::get_name);
        check(found != monsters.end() && found->get_parts().size() == 7 && found->get_parts().front() == target_part(80, 70, 60, 0, 15, 15, 20, 35).with_stun(found->get_parts().front().get_stun()) && found->get_parts().front().get_stun() > 0, "the parts of Rathian");
        check(found != monsters.end() && found->get_poison() && found->get_poison()->get_threshold() == 200 && found->get_poison()->get_growth() == 75, "the poison of Rathian");
        check(std::ranges::is_sorted(monsters, {}, &user_data::target::get_name), "the monsters are in the order of the alphabet");
        const auto immune = std::ranges::find(monsters, std::string("Lao-Shan Lung"), &user_data::target::get_name);
        check(immune != monsters.end() && !immune->get_poison(), "nothing poisons Lao-Shan Lung");
        const std::vector<user_data::weapon_move>& slashes = book.moves_of(weapon_class::great_sword);
        const auto slash = std::ranges::find(slashes, std::string("slash_3"), &user_data::weapon_move::get_name);
        check(slash != slashes.end() && slash->get_label() == "Charged Slash III" && slash->get_hits().size() == 1 && slash->get_hits().front().get_power() == 110, "a move with its hit");
        const auto back = slash->get_next().empty() ? slashes.end() : std::ranges::find(slash->get_next(), 52, &user_data::move_next::get_at) == slash->get_next().end() ? slashes.end() : slash;
        check(back != slashes.end(), "what follows it");
        check(slashes.at(slash->get_next().back().get_to()).get_name() == "idle", "the next move by its place");
        check(book.factor_of(weapon_class::lance).get_impact() == 72, "the factors of a class");
    }

    // the moves of a class on a part as if it were so high
    std::map<std::pair<std::string, std::string>, user_data::move_edge> steps_at(const attacker& weapon, const int low, const move_book& book, const user_data::stance how) {
        const std::vector<user_data::weapon_move>& moves = book.moves_of(weapon.get_class());
        std::map<std::pair<std::string, std::string>, user_data::move_edge> out;
        for (const user_data::move_edge& one : user_data::blade_steps(weapon, flesh(60, 60).raised_to(low), green, book, how)) {
            out.emplace(std::pair(moves.at(one.get_from()).get_name(), moves.at(one.get_to()).get_name()), one);
        }
        return out;
    }

    void hits_below_a_part(const move_book& book) {
        const target_part head = flesh(60).raised_to(227);
        check(head.is_reached_by(std::nullopt) && head.is_reached_by(228) && !head.is_reached_by(227) && head.get_cut() == 60 && head.raised_to(0) == flesh(60), "a hit has to get above the low end of a part");

        const auto ground = steps_at(great_sword(), 0, book, user_data::stance::plain);
        const auto air = steps_at(great_sword(), 300, book, user_data::stance::plain);
        check(ground.size() == air.size(), "the same moves");
        int missed = 0;
        for (const auto& [names, one] : ground) {
            const user_data::move_edge& high = air.at(names);
            if (names.first.starts_with("slash_")) {
                near(high.get_damage().get_total(), one.get_damage().get_total(), 0, names.first + " reaches 300");
                near(high.get_frames(), one.get_frames(), 0, names.first + " takes as long");
            }
            if (names.first == "side") {
                missed++;
                check(one.get_damage().get_total() > 0 && one.get_wear() > 0 && one.get_hits() == 1, "the side swing on the ground");
                check(high.get_damage().get_total() == 0 && high.get_wear() == 0 && high.get_hits() == 0 && high.get_frames() < one.get_frames(), "a swing into the air does nothing, not even wait");
            }
        }
        check(missed > 0, "the side swing is there");
        // a part so hard that every hit bounces
        const std::vector<user_data::weapon_move>& moves = book.moves_of(weapon_class::great_sword);
        const auto bounced = [&](const int low) {
            return std::ranges::any_of(user_data::blade_steps(great_sword(), flesh(10).raised_to(low), green, book), [&](const user_data::move_edge& one) { return moves.at(one.get_from()).get_name() == "side" && moves.at(one.get_to()).get_name() == "bounce"; });
        };
        check(bounced(0) && !bounced(300), "a swing into the air does not bounce");
        const user_data::chain nothing({}, 30, {}, 0, 0, false);
        near(user_data::whetstone_stop(nothing, 60, nothing).lost_frames(0), 0, 0, "a fight without damage loses nothing");

        const attacker katana(weapon_class::long_sword, 200, 0, {}, std::nullopt, {});
        for (const auto& [names, one] : steps_at(katana, 600, book, user_data::stance::filling)) {
            check(one.get_gauge() <= 0, names.first + " fills no gauge in the air");
        }
        check(std::ranges::any_of(steps_at(katana, 0, book, user_data::stance::filling), [](const auto& one) { return one.second.get_gauge() > 0; }), "on the ground it does");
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
    bool has_move(const user_data::chain& found, const std::string& name) {
        return std::ranges::contains(found.get_moves(), name);
    }

    // the sums of dual blades and their stamina are so large that the rounding makes the best circle look better than itself
    void large_sums_end() {
        std::mt19937 random(20261227);
        constexpr std::size_t places = 12;
        for (int round = 0; round < 300; round++) {
            std::vector<user_data::move_edge> ring;
            for (std::size_t from = 0; from < places; from++) {
                const double frames = 0.9 * static_cast<double>(random() % 400 + 1);
                user_data::damage_split split;
                split.add(damage_source::attack, static_cast<double>(random() % 100) / 3);
                ring.emplace_back(from, (from + 1) % places, frames, split, 0, 2 * frames);
            }
            const std::optional<std::vector<std::size_t>> found = user_data::best_cycle(ring, 0, 1e4);
            check(found && found->size() == places, "the only circle");
        }
    }

    // 0 spends the gauge for 100, 1 fills it for nothing, 2 leaves it as it is: 50 on average against its 60
    void a_chain_that_keeps_the_gauge() {
        const auto circle = [](const std::size_t place, const double damage, const double gauge) {
            user_data::damage_split split;
            split.add(damage_source::attack, damage);
            return user_data::move_edge(place, place, 1, split, 0, gauge);
        };
        const std::optional<user_data::gauge_mix> level = user_data::best_mix({circle(0, 100, -10), circle(1, 0, 10), circle(2, 60, 0)});
        check(level && level->get_spending() == std::vector<std::size_t>{2} && !level->get_filling(), "a chain that keeps the gauge level needs no other");
        const std::optional<user_data::gauge_mix> both = user_data::best_mix({circle(0, 100, -10), circle(1, 0, 10), circle(2, 40, 0)});
        check(both && both->get_spending() == std::vector<std::size_t>{0} && both->get_filling() == std::vector<std::size_t>{1}, "not one that does less than the two");
    }

    // every way of at most so many steps, one after another
    void walk(const std::vector<user_data::move_edge>& steps, const std::size_t place, const std::size_t end, const double done, const int left, const std::function<double(const user_data::move_edge&)>& worth, double& best) {
        if (place == end) {
            best = std::max(best, done);
        }
        for (const user_data::move_edge& one : steps) {
            if (left > 0 && one.get_from() == place) {
                walk(steps, one.get_to(), end, done + worth(one), left - 1, worth, best);
            }
        }
    }

    void whetstone_stops(const move_book& book) {
        using enum weapon_class;
        const target_part part(60, 60, 0, 0, 0, 0, 0, 0);
        const std::map<weapon_class, double> put_away = {{great_sword, 32}, {hammer, 39}, {lance, 48}, {sword_and_shield, 2}, {dual_blades, 28}, {long_sword, 35}, {hunting_horn, 41}, {gunlance, 48}};
        int hits_before = 0;
        for (const auto& [kind, frames] : put_away) {
            const std::string name = user_data::class_name(kind);
            const auto with = [kind](std::set<int> thresholds) { return attacker(kind, 200, 0, {}, std::nullopt, std::move(thresholds), user_data::weapon_shells(0, 1, 15, 5, 36, 12)); };
            const attacker weapon = with({});
            const user_data::stance how = kind == long_sword ? user_data::stance::filling : user_data::stance::plain;
            const std::vector<user_data::weapon_move>& moves = book.moves_of(kind);
            const std::vector<user_data::move_edge> steps = user_data::blade_steps(weapon, part, white, book, how);
            const std::vector<std::size_t> circle = user_data::best_cycle(steps).value();
            const double rate = user_data::chain_of(circle, steps, moves).get_rate();
            const user_data::whetstone_stop stop = user_data::stop_for_whetstone({weapon, part, book}, white, white, rate);
            near(stop.get_frames(), 185, 0, "370 units: " + name);
            check(stop.get_before().get_frames() >= frames && (kind == sword_and_shield || has_move(stop.get_before(), "Sheathe")), "the weapon is put away: " + name);
            check(stop.get_after().get_hits() > 0 && (kind == great_sword || kind == hammer || stop.get_after().get_moves().front() == "Draw Attack"), "a draw attack follows: " + name);
            near(user_data::stop_for_whetstone({with({ids::fast_sharpening}), part, book}, white, white, rate).get_frames(), 115, 0, "Sharpening Skl Inc skips 140 units: " + name);

            const user_data::whetstone_stop blunt = user_data::stop_for_whetstone({weapon, part, book}, yellow, white, rate);
            if (stop.get_before().get_hits() > 0 && blunt.get_before().get_moves() == stop.get_before().get_moves()) {
                hits_before++;
                check(blunt.get_before().get_damage().get_total() < stop.get_before().get_damage().get_total(), "the last hits have the worn colour: " + name);
            }

            const auto place_of = [&](const std::string_view move) { return static_cast<std::size_t>(std::ranges::find(moves, move, &user_data::weapon_move::get_name) - moves.begin()); };
            const auto worth = [&](const user_data::move_edge& one) { return one.get_damage().get_total() - rate * one.get_frames(); };
            const std::size_t gate = place_of(kind == sword_and_shield ? "idle" : "sheathe");
            double best = -1e9;
            for (const std::size_t step : circle) {
                const std::size_t place = steps.at(step).get_from();
                double out = -1e9;
                double in = -1e9;
                walk(steps, place, gate, 0, 5, worth, out);
                for (const user_data::move_next& next : user_data::move_named(moves, "sharpen").get_next()) {
                    walk(steps, next.get_to(), place, 0, 6, worth, in);
                }
                best = std::max(best, out + in);
            }
            // a longer way may be better still
            const double found = -rate * (stop.lost_frames(rate) - 185 - frames);
            check(found >= best - 1e-6 && found <= best + rate * 3, std::format("the best way out and back: {}, {} instead of {}", name, found, best));
        }
        check(hits_before > 0, "some hit on the way out");

        // the way out and back has no shells to fire, however much its hits are worth
        const attacker gun(gunlance, 200, 0, {}, user_data::weapon_sharpness(6, {50, 100, 150, 200, 250, 300, 450}), {}, user_data::weapon_shells(0, 1, 15, 5, 36, 12));
        for (const double poison_of_hit : {0, 5, 10, 20}) {
            user_data::blade_plans plans(gun, part, book, poison_of_hit);
            for (int colour = 0; colour <= plans.get_top(); colour++) {
                const user_data::whetstone_stop& stop = plans.stop_of(colour, plans.get_top(), {});
                check(!has_move(stop.get_before(), "Shell") && !has_move(stop.get_after(), "Shell") && !has_move(stop.get_before(), "Reload") && !has_move(stop.get_after(), "Reload"), std::format("a stop without shells, {} for a hit, colour {}", poison_of_hit, colour));
            }
        }
    }

    void price_of_the_bar(const move_book& book) {
        const target_part part(60, 60, 0, 0, 0, 0, 0, 0);
        const attacker weapon(weapon_class::sword_and_shield, 200, 0, {}, user_data::weapon_sharpness(6, {50, 100, 150, 200, 250, 300, 450}), {});
        user_data::blade_plans plans(weapon, part, book);
        const user_data::blade_bar& bar = plans.get_bar();
        const int top = plans.get_top();
        const int below = bar.next_below(top);
        const double lost = plans.stop_of(top, top, {}).lost_frames(plans.plan_of(top, {}, 0).get_cycle().get_rate());
        near(plans.frames_of_wear(top, {bar.get_length() - 100, 5}), lost / 100, 1e-9, "100 units pay for the whetstone that brings them back");
        near(plans.frames_of_wear(top, {0, 5}), lost / plans.get_restored(), 1e-9, "no more than one brings back");
        near(plans.frames_of_wear(top, {bar.get_length() - 100, 5, 0.5}), lost / 200, 1e-9, "half the thrift");
        check(plans.frames_of_wear(top, {bar.get_length() - 100, 0}) == 0, "nothing without whetstones");
        check(plans.frames_of_wear(below, {bar.end_of(top), 5}) == 0 && plans.frames_of_wear(below, {bar.end_of(top) - 10, 5}) > 0, "nothing for a colour that is never brought back");
    }

    // between two whetstones: what one brings back, without the hits on the way out and back
    void wear_between_whetstones(const move_book& book) {
        const target_part part(60, 60, 0, 0, 0, 0, 0, 0);
        for (const weapon_class kind : {weapon_class::great_sword, weapon_class::hammer, weapon_class::lance, weapon_class::sword_and_shield}) {
            const attacker weapon(kind, 200, 0, {}, user_data::weapon_sharpness(6, {0, 0, 0, 450, 450, 450, 450}), {ids::blunt, ids::weak_sharpening});
            user_data::blade_plans plans(weapon, part, book);
            // a whetstone never fills the bar then
            const user_data::whetstone_use use(plans.get_bar().get_length() - plans.get_restored() - 5, 2);
            user_data::blade_fight one(plans, user_data::song_plan(weapon, book, {}, 0, false), use);
            one.run();
            const int top = plans.get_top();
            const user_data::chain& cycle = plans.plan_of(top, {}, plans.frames_of_wear(top, use)).get_cycle();
            const user_data::whetstone_stop& stop = plans.stop_of(top, top, {});
            const double units = plans.get_restored() - stop.get_before().get_wear() - stop.get_after().get_wear();
            const std::string name = user_data::class_name(kind);
            // attacks, out, back, attacks
            if (one.get_sharpenings() != 2 || one.get_hits().size() < 5) {
                check(false, "sharpened twice: " + name);
                continue;
            }
            check(stop.get_after().get_wear() > 0, "the draw attack wears the blade: " + name);
            near(one.get_hits().at(3).get_frames(), units / cycle.get_wear() * cycle.get_frames(), 1e-6, "the attacks between two whetstones: " + name);
        }
    }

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
            {great_sword, 20, 0, false, false, 0.55882}, {great_sword, 20, 0, false, true, 0.55882}, {great_sword, 20, 30, false, false, 0.70588},
            {great_sword, 20, 30, false, true, 0.70588}, {great_sword, 20, 0, true, false, 0.46405}, {great_sword, 20, 0, true, true, 0.51825},
            {great_sword, 20, 30, true, false, 0.52941}, {great_sword, 20, 30, true, true, 0.59124}, {great_sword, 60, 0, false, false, 1.32099},
            {great_sword, 60, 0, false, true, 1.46575}, {great_sword, 60, 30, false, false, 1.38272}, {great_sword, 60, 30, false, true, 1.53425},
            {great_sword, 60, 0, true, false, 1.32099}, {great_sword, 60, 0, true, true, 1.46575}, {great_sword, 60, 30, true, false, 1.38272},
            {great_sword, 60, 30, true, true, 1.53425}, {great_sword, 120, 0, false, false, 2.47977}, {great_sword, 120, 0, false, true, 2.73248},
            {great_sword, 120, 30, false, false, 2.53757}, {great_sword, 120, 30, false, true, 2.79618}, {great_sword, 120, 0, true, false, 2.47977},
            {great_sword, 120, 0, true, true, 2.73248}, {great_sword, 120, 30, true, false, 2.53757}, {great_sword, 120, 30, true, true, 2.79618},
            {hammer, 20, 0, false, false, 0.64286}, {hammer, 20, 30, false, false, 0.82143}, {hammer, 20, 0, true, false, 0.43871},
            {hammer, 20, 30, true, false, 0.53548}, {hammer, 60, 0, false, false, 1.26303}, {hammer, 60, 30, false, false, 1.35500},
            {hammer, 60, 0, true, false, 1.26303}, {hammer, 60, 30, true, false, 1.35500}, {hammer, 120, 0, false, false, 2.38150},
            {hammer, 120, 30, false, false, 2.46821}, {hammer, 120, 0, true, false, 2.38150}, {hammer, 120, 30, true, false, 2.46821},
            {lance, 20, 0, false, false, 0.31034}, {lance, 20, 30, false, false, 0.48276}, {lance, 20, 0, true, false, 0.47222},
            {lance, 20, 30, true, false, 0.68056}, {lance, 60, 0, false, false, 1.31783}, {lance, 60, 30, false, false, 1.51163},
            {lance, 60, 0, true, false, 1.31783}, {lance, 60, 30, true, false, 1.51163}, {lance, 120, 0, false, false, 2.45238},
            {lance, 120, 30, false, false, 2.63095}, {lance, 120, 0, true, false, 2.45238}, {lance, 120, 30, true, false, 2.63095},
            {sword_and_shield, 20, 0, false, false, 0.22222}, {sword_and_shield, 20, 30, false, false, 0.35294}, {sword_and_shield, 20, 0, true, false, 0.31646},
            {sword_and_shield, 20, 30, true, false, 0.56962}, {sword_and_shield, 60, 0, false, false, 0.93968}, {sword_and_shield, 60, 30, false, false, 1.17169},
            {sword_and_shield, 60, 0, true, false, 0.93968}, {sword_and_shield, 60, 30, true, false, 1.17169}, {sword_and_shield, 120, 0, false, false, 1.72632},
            {sword_and_shield, 120, 30, false, false, 1.93684}, {sword_and_shield, 120, 0, true, false, 1.72632}, {sword_and_shield, 120, 30, true, false, 1.93684},
            {hunting_horn, 20, 0, false, false, 0.30303}, {hunting_horn, 20, 30, false, false, 0.45455}, {hunting_horn, 20, 0, true, false, 0.29762},
            {hunting_horn, 20, 30, true, false, 0.44538}, {hunting_horn, 60, 0, false, false, 0.83893}, {hunting_horn, 60, 30, false, false, 0.95078},
            {hunting_horn, 60, 0, true, false, 0.83893}, {hunting_horn, 60, 30, true, false, 0.95078}, {hunting_horn, 120, 0, false, false, 1.57292},
            {hunting_horn, 120, 30, false, false, 1.67708}, {hunting_horn, 120, 0, true, false, 1.57292}, {hunting_horn, 120, 30, true, false, 1.67708}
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
            const user_data::chain found = user_data::blade_chain({weapon, {one.part, one.part, 0, 25, 0, 0, 0, 0}, book}, yellow);
            near(found.get_damage().get_total() / found.get_frames(), one.rate, one.rate / 1000,
                 std::format("class {} on {} with element {}{}{}", static_cast<int>(one.kind), one.part, one.element, one.esp ? ", ESP" : "", one.focus ? ", Focus" : ""));
        }
    }

    std::vector<std::pair<std::string, user_data::weapon_stats>> weapons_of(const user_data::loaded_game& game, const std::set<weapon_class>& kinds) {
        std::vector<std::pair<std::string, user_data::weapon_stats>> out;
        for (const data_structures::weapon& one : game.get_weapons().get_weapons()) {
            if (const user_data::weapon_stats& stats = game.weapon_stats_of(one.get_id()); kinds.contains(stats.get_class())) {
                out.emplace_back(one.get_name(), stats);
            }
        }
        return out;
    }

    bool is_shooter(const weapon_class kind) {
        return kind == weapon_class::bow || data_structures::is_bowgun(kind);
    }

    // of a fight that can be longer
    double in_five_minutes(const user_data::damage_result& result) {
        return result.get_damage().get_total() * user_data::fight_frames / result.get_frames();
    }

    // never moves and never dies, its thresholds grow as in most quests
    user_data::rank_effect usual_rank(const double rank_damage = 1) {
        return user_data::rank_effect(user_data::hunt_rank::g, rank_damage, 1, std::make_shared<const user_data::body_motion>()).with_health(0, 0, 4);
    }

    user_data::target only(const target_part& part, const std::optional<user_data::monster_poison>& poison) {
        return {"", {part}, poison, 0, {}, {usual_rank()}};
    }

    // the same monster that never moves, every part in reach
    user_data::target standing(const user_data::target& monster, const double rank_damage = 1) {
        return {monster.get_name(), monster.get_parts(), monster.get_poison(), monster.get_icon(), monster.get_aims().get_body(), {usual_rank(rank_damage)}};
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
        check(little.get_sharpenings() > 0 && much.get_sharpenings() > 0, "a good blade is sharpened");
        check(little.get_total() < much.get_total(), "less of the best colour does less");
        check(blade(200, {ids::blunt}).get_total() < much.get_total(), "Blunt wears the blade more");
        check(blade(200, {ids::weak_sharpening}).get_total() < much.get_total(), "Sharpening Skl Half brings back less");
        check(blade(10, {ids::fast_sharpening}).get_total() > little.get_total(), "Sharpening Skl Inc saves time");
        check(blade(200, {ids::sharp_sword}).get_total() > much.get_total(), "Sharp Sword wears the blade less");
        check(blade(200, {}, 15).is_bouncing() && !blade(200, {ids::esp}, 15).is_bouncing() && !much.is_bouncing(), "a hard part stops the blade");
        check(blade(200, {ids::esp}, 15).get_total() > blade(200, {}, 15).get_total(), "ESP goes on through a hard part");
        check(much.get_part() == 0, "the part that takes the most");
        // a hundredth of a colour more never does less
        check(blade(450).get_sharpenings() < much.get_sharpenings(), "a long bar needs the fewest");
    }

    // no other level of the bar, no other number of whetstones and no other care for the blade does more
    user_data::dose_rate poison_rate_of(const attacker& weapon, const user_data::blade_fight& fight) {
        double hits = 0;
        for (const user_data::hit_run& one : fight.get_hits()) {
            hits += one.get_hits();
        }
        return user_data::blade_rates(weapon, fight.get_damage(), hits, 0, user_data::fight_frames).poison;
    }

    void best_time_to_sharpen(const user_data::loaded_game& game, const weapon_class kind, const std::set<int>& thresholds) {
        const auto all = weapons_of(game, {kind});
        for (const std::string_view name : {"Rathian", "Basarios"}) {
            const user_data::target& monster = game.monster_named(std::string(name));
            for (std::size_t place = 0; place < all.size(); place++) {
                // where the last poisoning is cut short takes the finest search
                if (place % 9 != 0 && !std::ranges::contains(all.at(place).second.get_attributes(), weapon_attribute::poison, &attribute_value::get_kind)) {
                    continue;
                }
                const attacker weapon = user_data::attacker_with(all.at(place).second, thresholds, {});
                const user_data::target one_part = only(monster.get_parts().front(), monster.get_poison());
                const double found = user_data::five_minutes(weapon, one_part, game.get_moves()).get_damage().get_total();
                user_data::blade_plans plans(weapon, one_part.get_parts().front(), game.get_moves());
                double best = 0;
                std::string how;
                for (int level = 0; level < plans.get_bar().get_length(); level += 3) {
                    for (int most = 0; most <= 20; most++) {
                        for (const double thrift : {0.0, 0.25, 0.5, 0.75, 1.0}) {
                            user_data::blade_fight other(plans, user_data::song_plan(weapon, game.get_moves(), {}, 0, false), {level, most, thrift});
                            other.run();
                            const double done = other.get_damage().get_total() + (one_part.get_poison() ? user_data::poison_damage(*one_part.get_poison_before_rank(), poison_rate_of(weapon, other)) : 0);
                            if (done > best) {
                                best = done;
                                how = std::format("{} times at {} with thrift {}", most, level, thrift);
                            }
                        }
                    }
                }
                check(found >= best * 0.997, std::format("{}{} on {}: {} does {:.0f}, found {:.0f}, {:.2f} %", all.at(place).first, thresholds.empty() ? "" : " with a skill", name, how, best, found, 100 * (found / best - 1)));
            }
        }
    }

    // The part is chosen before the finest search for the time to sharpen, so another one may do a little more.
    void best_part_of_the_monster(const user_data::loaded_game& game, const weapon_class kind) {
        const auto all = weapons_of(game, {kind});
        for (const std::string_view name : {"Rathian", "Black Gravios", "Velocidrome", "Basarios"}) {
            const user_data::target monster = standing(game.monster_named(std::string(name)));
            for (std::size_t place = 0; place < all.size(); place++) {
                if (place % 4 != 0 && !std::ranges::contains(all.at(place).second.get_attributes(), weapon_attribute::poison, &attribute_value::get_kind)) {
                    continue;
                }
                const attacker weapon = user_data::attacker_with(all.at(place).second, {}, {});
                const user_data::damage_result whole = user_data::five_minutes(weapon, monster, game.get_moves());
                const double found = whole.get_damage().get_total();
                // where the last poisoning is cut short is not looked for
                const double cut = whole.get_damage().get(damage_source::poison) > 0 ? monster.get_poison()->get_rate() * monster.get_poison()->get_length() : 0;
                for (const target_part& part : monster.get_parts()) {
                    const double alone = user_data::five_minutes(weapon, only(part, monster.get_poison()), game.get_moves()).get_damage().get_total();
                    check(found >= alone * 0.997 - cut, std::format("{} on {}: {:.1f}, one part alone {:.1f}", all.at(place).first, name, found, alone));
                }
            }
        }
    }

    // more of the bar is never worse, but for what the search for the best time leaves out
    void longer_bars(const user_data::loaded_game& game, const weapon_class kind) {
        constexpr int sharpness_1 = 29;
        // more damage makes it angry sooner, and then it takes less
        const user_data::target rathian = game.monster_named("Rathian").with_statuses(game.monster_named("Rathian").get_statuses(), std::nullopt);
        for (const auto& [name, stats] : weapons_of(game, {kind})) {
            const double plain = in_five_minutes(user_data::five_minutes(user_data::attacker_with(stats, {}, {}), rathian, game.get_moves()));
            const double longer = in_five_minutes(user_data::five_minutes(user_data::attacker_with(stats, {sharpness_1}, {}), rathian, game.get_moves()));
            // a sleep that comes just before the end of a monster is lost
            const bool sleeps = std::ranges::contains(stats.get_attributes(), weapon_attribute::sleep, &attribute_value::get_kind);
            check(longer >= plain * (sleeps ? 0.97 : 0.995), std::format("{} with Sharpness +1: {} after {}", name, longer, plain));
        }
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

    // the attack after a whetstone is drawn too, of every blade
    void drawn_attacks(const user_data::loaded_game& game) {
        using enum weapon_class;
        for (const weapon_class kind : {great_sword, hammer, lance, sword_and_shield, dual_blades, long_sword, hunting_horn, gunlance}) {
            const std::optional<user_data::weapon_shells> shells = kind == gunlance ? std::optional(user_data::weapon_shells(0, 1, 15, 5, 36, 12)) : std::nullopt;
            const auto fight = [&](const std::set<int>& thresholds) {
                return user_data::five_minutes({kind, 300, -100, {}, user_data::weapon_sharpness(0, {40, 50, 60, 110, 450, 450, 450}), thresholds, shells}, {"", {{60, 60, 0, 0, 0, 0, 0, 0}}, std::nullopt}, game.get_moves());
            };
            const user_data::damage_result plain = fight({});
            const std::string name = user_data::class_name(kind);
            check(plain.get_sharpenings() > 0, name + " is sharpened");
            check(fight({ids::art_of_unsheathing}).get_total() > plain.get_total(), name + " gains from Art of Unsheathing");
            const std::vector<user_data::weapon_move>& moves = game.get_moves().moves_of(kind);
            const auto follows = [&](const std::string& first, const std::string& second) {
                return std::ranges::any_of(user_data::move_named(moves, first).get_next(), [&](const user_data::move_next& next) { return moves.at(next.get_to()).get_name() == second; });
            };
            check(follows("idle", "sheathe") && follows("sheathe", "draw"), name + " can be put away and drawn at once");
        }
        // a charge begun with the hammer on the back
        const std::vector<user_data::weapon_move>& moves = game.get_moves().moves_of(hammer);
        for (const std::string release : {"release_0", "release_1", "release_2"}) {
            check(user_data::move_named(moves, release + "_drawn").get_hits().size() == user_data::move_named(moves, release).get_hits().size(), release + " has the same hits when drawn");
        }
    }

    double rate_of(const user_data::fight_plan& plan) {
        const double opening = plan.get_opening() ? plan.get_opening()->get_frames() : 0;
        const double before = plan.get_opening() ? plan.get_opening()->get_damage().get_total() : 0;
        const user_data::chain& cycle = plan.get_cycle();
        return (before + (user_data::fight_frames - opening) * cycle.get_damage().get_total() / cycle.get_frames()) / user_data::fight_frames;
    }

    // against merilnik.py, which goes through every state of the gauge and plays five minutes by the best rule it finds
    void gauges_of_the_game(const move_book& book) {
        struct expected {
            weapon_class kind;
            int part;
            int element;
            std::set<int> thresholds;
            double rate;
        };
        using enum weapon_class;
        const std::vector<expected> all = {
            {dual_blades, 30, 0, {}, 0.75153}, {dual_blades, 60, 0, {}, 1.35053}, {dual_blades, 120, 0, {}, 2.40571}, {dual_blades, 30, 40, {}, 1.25064}, {dual_blades, 60, 40, {}, 1.76869},
            {dual_blades, 30, 0, {ids::runner}, 0.80876}, {dual_blades, 60, 0, {ids::runner}, 1.44576}, {dual_blades, 120, 0, {ids::runner}, 2.58591}, {dual_blades, 60, 40, {ids::runner}, 1.90924},
            {dual_blades, 15, 40, {ids::esp}, 0.89525}, {dual_blades, 15, 40, {ids::esp, ids::runner}, 0.90438},
            {long_sword, 30, 0, {}, 0.68373}, {long_sword, 60, 0, {}, 1.38396}, {long_sword, 120, 0, {}, 2.69491}, {long_sword, 60, 40, {}, 1.62651},
            {long_sword, 30, 0, {ids::focus}, 0.68304}, {long_sword, 60, 0, {ids::focus}, 1.38584}, {long_sword, 120, 0, {ids::focus}, 2.69480}, {long_sword, 60, 40, {ids::focus}, 1.62847},
        };
        for (const expected& one : all) {
            const attacker weapon(one.kind, 200, 0, {{weapon_attribute::fire, one.element}}, std::nullopt, one.thresholds);
            near(rate_of(user_data::class_plan({weapon, {one.part, one.part, 0, 25, 0, 0, 0, 0}, book}, yellow)), one.rate, one.rate * 0.02,
                 std::format("class {} on {} with element {}{}", static_cast<int>(one.kind), one.part, one.element, one.thresholds.empty() ? "" : " and a skill"));
        }
    }

    // Distracted takes a fifth of what fills the gauge, on hard parts a chain then keeps it level by itself
    void gauge_kept_level(const user_data::loaded_game& game) {
        const user_data::weapon_stats& katana = game.weapon_stats_of(game.get_weapons().find("Iron Katana")->get_id());
        for (const std::string_view name : {"Gravios", "Shogun Ceanataur"}) {
            const auto damage = [&](std::set<int> thresholds) { return in_five_minutes(user_data::five_minutes(user_data::attacker_with(katana, std::move(thresholds), {}), game.monster_named(std::string(name)), game.get_moves())); };
            const double slower = damage({ids::distracted});
            check(slower > 0.8 * damage({}) && slower <= damage({}), std::format("Iron Katana with Distracted on {}: {}", name, slower));
        }
    }

    void shells_of_the_game(const move_book& book) {
        const std::vector<user_data::weapon_shells> shells = {{0, 2, 15, 5, 36, 12}, {1, 2, 32, 8, 36, 12}, {2, 2, 22, 11, 36, 12}};
        const std::vector<std::array<double, 3>> rates = {{0.41398, 1.27861, 2.03123}, {0.49109, 1.24131, 1.99010}, {0.45141, 1.25860, 1.99017}};
        const auto gunlance = [](const user_data::weapon_shells& one, std::set<int> thresholds) { return attacker(weapon_class::gunlance, 200, 0, {}, std::nullopt, std::move(thresholds), one); };
        const auto plan = [&](const attacker& weapon, const int cut, const int colour = yellow) { return user_data::class_plan({weapon, {cut, cut, 0, 25, 0, 0, 0, 0}, book}, colour); };
        const auto speed = [](const user_data::fight_plan& one) { return one.get_cycle().get_damage().get_total() / one.get_cycle().get_frames(); };
        for (std::size_t kind = 0; kind < shells.size(); kind++) {
            std::size_t part = 0;
            for (const int cut : {25, 60, 100}) {
                near(speed(plan(gunlance(shells.at(kind), {}), cut)), rates.at(kind).at(part), rates.at(kind).at(part) * 0.005, std::format("shells {} on {}", kind, cut));
                part++;
            }
            for (const int cut : {25, 100}) {
                const double bare = speed(plan(gunlance(shells.at(kind), {}), cut));
                check(speed(plan(gunlance(shells.at(kind), {ids::gunnery_master}), cut)) >= bare && speed(plan(gunlance(shells.at(kind), {ids::capacity_up}), cut)) >= bare, "a skill for the shells takes nothing away");
            }
            const attacker without = gunlance({shells.at(kind).get_kind(), 2, 0, 0, 0, 0}, {});
            check(speed(plan(gunlance(shells.at(kind), {}), 100, white)) >= speed(plan(without, 100, white)), "shells take nothing away");
        }
        check(has_move(plan(gunlance(shells.at(2), {}), 25).get_cycle(), "Shell") && has_move(plan(gunlance(shells.at(2), {}), 25).get_cycle(), "Reload"), "a hard part is shelled");
        // 100 percent with yellow: 4 hits of 36 and 12 at 25 percent, at 0:00, 2:00 and 4:00
        const std::optional<user_data::chain> fire = plan(gunlance(shells.at(0), {}), 25).get_opening();
        check(fire.has_value(), "Wyvern's Fire is worth its time on a hard part");
        if (fire) {
            near(fire->get_damage().get_total(), 3 * 4 * (36 + 3), 1e-9, "three of them");
            near(fire->get_wear(), 3 * 20, 1e-9, "each wears the blade by 20");
        }
        // Long goes on to the soft part behind the hard one
        const user_data::target two("", {{25, 25, 0, 50, 0, 0, 0, 0}, {100, 100, 0, 10, 0, 0, 0, 0}}, std::nullopt, 0, {{0, 60, {0, 0, 200}, {0, 0, 200}}, {1, 60, {0, 0, 0}, {0, 0, 0}}});
        check(two.get_aims().shell_fire_at(1, 2, book) == 50 && two.get_aims().shell_fire_at(0, 2, book) == 50, "the most fire a shell finds");
        check(user_data::target("", two.get_parts(), std::nullopt).get_aims().shell_fire_at(1, 2, book) == 10, "without a body it stays on the part");
        const std::optional<user_data::chain> faster = plan(gunlance(shells.at(0), {ids::gunnery_king}), 25).get_opening();
        check(faster && faster->get_damage().get_total() == 4 * 4 * (43 + 3), "four with Gunnery King, 36 * 1.2 is 43");
    }

    void demon_mode(const move_book& book) {
        const attacker weapon(weapon_class::dual_blades, 200, 0, {}, std::nullopt, {});
        const user_data::fight_plan plan = user_data::class_plan({weapon, {60, 60, 0, 0, 0, 0, 0, 0}, book}, yellow);
        check(has_move(plan.get_cycle(), "Demon Mode"), "the demon mode is used");
        check(plan.get_opening() && plan.get_opening()->get_frames() <= 300, "one is over in ten seconds");
        near(plan.get_cycle().get_gauge(), 0, 1e-6, "the stamina comes back before the next one");
    }

    attacker horn(std::vector<int> notes, std::set<int> thresholds = {}, const int element = 0) {
        return {weapon_class::hunting_horn, 200, 0, {{weapon_attribute::fire, element}}, user_data::weapon_sharpness(6, {50, 60, 70, 80, 450, 450, 450}), std::move(thresholds), std::nullopt, std::move(notes)};
    }

    std::vector<std::vector<int>> every_horn(const user_data::loaded_game& game) {
        std::set<std::vector<int>> out;
        for (const data_structures::weapon& one : game.get_weapons().get_weapons()) {
            if (const std::vector<int>& notes = game.weapon_stats_of(one.get_id()).get_notes(); !notes.empty()) {
                out.insert(notes);
            }
        }
        return {out.begin(), out.end()};
    }

    void effects_of_songs(const move_book& book) {
        const auto effects = [&](std::vector<int> notes) { return user_data::song_effects(horn(std::move(notes)), book); };
        check(effects({2, 3, 5}) == std::set{0, 2} && effects({1, 4, 5}) == std::set{0, 1} && effects({1, 3, 4}) == std::set{0, 30} && effects({2, 4, 7}) == std::set{0}, "the songs of a horn that count");
        check(effects({}).empty(), "a weapon without notes has none");
        const attacker weapon = horn({2, 3, 5}, {}, 30);
        check(user_data::with_songs(weapon, {2}, book).get_attack() == 240 && user_data::with_songs(weapon, {1}, book).get_attack() == 230, "the attack after the second time");
        const attacker element = user_data::with_songs(weapon, {30}, book);
        check(element.get_attack() == 200 && element.get_attributes().at(0).get_value() == 36, "the element after the second time");
        check(user_data::with_songs(weapon, {0}, book).has(ids::esp) && !weapon.has(ids::esp), "Movement Speed Up twice is ESP");
        user_data::damage_split whole;
        whole.add(damage_source::attack, 120);
        whole.add(damage_source::sharpness, 12);
        whole.add(damage_source::element, 36);
        const user_data::damage_split split = user_data::split_songs(whole, weapon, user_data::with_songs(weapon, {2, 30}, book));
        near(split.get(damage_source::attack), 100, 1e-6, "the attack without the songs");
        near(split.get(damage_source::element), 30, 1e-6, "the element without the songs");
        near(split.get(damage_source::songs), 28, 1e-6, "what the songs add");
        near(split.get_total(), whole.get_total(), 1e-6, "nothing is lost");
    }

    // by hand: 12 frames until the hunter stands, 60 of the recital, 40 to the first note of a stance, 60 to the same one again
    void recitals(const move_book& book) {
        const auto played = [&](std::vector<int> notes, const std::set<int>& effects) { return user_data::play_songs({horn(std::move(notes), {ids::esp}), flesh(10), book}, yellow, effects); };
        const user_data::recital attack = played({2, 3, 5}, {2});
        near(attack.get_chain().get_frames(), 13 + 61 + 40 + 69 + 40 + 60 + 34, 1e-9, "purple, red, red");
        near(attack.get_sounds().at(2), 13 + 61 + 40 + 69 + 40 + 60, 1e-9, "the song begins with the last note");
        near(played({2, 3, 5}, {0}).get_chain().get_frames(), 13 + 61 + 40 + 60 + 34, 1e-9, "purple, purple");
        const user_data::recital both = played({2, 3, 5}, {0, 2});
        near(both.get_chain().get_frames(), 13 + 61 + 40 + 60 + 69 + 40 + 60 + 34, 1e-9, "purple, purple, red, red are two songs");
        check(both.get_sounds().at(0) < both.get_sounds().at(2), "one after the other");
        // out of a swing the stance of the last note is the nearest and its time runs from the end of the swing, which is cut by 10 frames
        const user_data::recital element = user_data::play_songs({horn({1, 3, 4}, {ids::esp}), flesh(10), book}, yellow, {30});
        near(element.get_chain().get_frames(), -10 + 40 + 85 + 40 + 70 + 40 + 66 + 40 + 34, 1e-9, "a song that begins with the last note of the horn");
        near(element.get_sounds().at(30), -10 + 40 + 85 + 40 + 70 + 40 + 66 + 40, 1e-9, "and its sound");
        check(attack.get_chain().get_damage().get_total() > 0 && attack.get_chain().get_wear() > 0, "the swings hit");
        const user_data::recital hard = user_data::play_songs({horn({2, 3, 5}), flesh(10), book}, yellow, {2});
        near(hard.get_chain().get_frames(), attack.get_chain().get_frames(), 1e-9, "a swing that would bounce does not stop the recital");
        check(hard.get_chain().get_damage().get_total() < attack.get_chain().get_damage().get_total(), "but does nothing");
    }

    // the rounding must not end a fight where a song ends
    void fights_take_five_minutes(const user_data::loaded_game& game) {
        for (const auto& [name, stats] : weapons_of(game, {weapon_class::hunting_horn})) {
            for (const std::set<int>& thresholds : {std::set<int>{}, {ids::flute_expert}, {ids::flute_expert, 29}}) {
                const attacker weapon = user_data::attacker_with(stats, thresholds, {});
                for (const std::string_view monster : {"Rathian", "Velocidrome"}) {
                    user_data::blade_plans plans(weapon, game.monster_named(std::string(monster)).get_parts().front(), game.get_moves());
                    for (const int most : {0, 20}) {
                        user_data::blade_fight one(plans, user_data::song_plan(weapon, game.get_moves(), {}, 0, false), {0, most});
                        one.run();
                        near(one.get_attacking() + one.get_stopped(), user_data::fight_frames, 0.01, std::format("{} on {}, at most {} whetstones", name, monster, most));
                    }
                }
            }
        }
    }

    void lengths_of_songs(const move_book& book) {
        const user_data::recital again({{}, 100, {}, 0, 0, false}, {{0, 50}, {2, 80}});
        const auto plan = [&](const std::set<int>& thresholds = {}, const int most = 9, const bool together = false) { return user_data::song_plan(horn({2, 3, 5}, thresholds), book, {0, 2}, most, together); };
        user_data::song_plan one = plan();
        check(one.active_at(0) == std::set{0, 2} && one.active_at(2699) == std::set{0, 2} && one.active_at(2700) == std::set{0} && one.active_at(5400).empty(), "both songs last their time");
        check(one.next_end(0) == 2700 && one.next_end(2700) == 5400 && one.next_end(5400) == user_data::song_plan::never, "and end one after the other");
        check(plan({ids::flute_expert}).next_end(0) == 3600, "Flute Expert makes them longer");
        check(one.next_songs(0) == std::set{2} && plan({}, 9, true).next_songs(0) == std::set{0, 2}, "a song is played alone or with the others");
        check(plan({}, 0).next_songs(0).empty(), "no more than allowed");
        near(one.latest_start(again), 2620, 1e-9, "the last note comes before the end");
        one.play(again, 1000);
        // 2700 + 1800 is more than 2700 from the frame 1080
        near(one.next_end(0), 1080 + 2700, 1e-9, "playing it again does not give more than the full time");
        user_data::song_plan late = plan();
        late.play(again, 2620);
        near(late.next_end(2700), 2700 + 1800, 1e-9, "at the end it adds its share");
        check(late.get_replays() == 1 && late.get_frames() == 100, "the time is counted");
    }

    void songs_in_a_fight(const user_data::loaded_game& game) {
        const move_book& book = game.get_moves();
        const auto fight = [&](const std::vector<int>& notes, const int cut, const std::set<int>& thresholds = {}, const int element = 0) {
            return user_data::five_minutes(horn(notes, thresholds, element), {"", {{cut, cut, 0, 30, 0, 0, 0, 0}}, std::nullopt}, book);
        };
        const user_data::damage_result bare = fight({}, 60);
        check(fight({1, 3, 4}, 60).get_total() == bare.get_total() && fight({1, 3, 4}, 60).get_damage().get(damage_source::songs) == 0, "without a song for the attack nothing changes on a soft part");
        check(fight({1, 3, 4}, 60, {}, 30).get_damage().get(damage_source::songs) > 0, "the element song counts with an element");
        const user_data::damage_result high = fight({2, 3, 5}, 60);
        const user_data::damage_result low = fight({1, 3, 5}, 60);
        check(high.get_total() > bare.get_total() && high.get_total() < bare.get_total() * 1.2, "Attack Up [Hi] adds less than its share");
        check(low.get_total() > bare.get_total() && low.get_total() < bare.get_total() * 1.15, "so does Attack Up [Lo]");
        check(high.get_recitals() > 0, "the song is worth playing again");
        const user_data::damage_result hard = fight({2, 4, 7}, 15);
        check(!hard.is_bouncing() && fight({}, 15).is_bouncing(), "Movement Speed Up goes on through a hard part");
        // a bounce ends a swing early, so on a part this hard ESP is worth a little less
        check(hard.get_total() <= fight({}, 15).get_total() && hard.get_total() >= fight({}, 15, {ids::esp}).get_total(), "between a horn without songs and ESP");
        const std::vector<std::vector<int>> horns = every_horn(game);
        check(horns.size() == 20, "every horn of the game");
        for (const std::vector<int>& notes : horns) {
            const std::string name = std::format("{}, {}, {}", notes.at(0), notes.at(1), notes.at(2));
            const user_data::damage_result one = fight(notes, 60, {}, 30);
            const user_data::damage_result expert = fight(notes, 60, {ids::flute_expert}, 30);
            check(one.get_total() >= fight({}, 60, {}, 30).get_total(), "songs take nothing away: " + name);
            check(expert.get_total() >= one.get_total() && expert.get_recitals() <= one.get_recitals(), "Flute Expert saves recitals: " + name);
        }
        // every frame is an attack, a song or a whetstone
        const attacker weapon = horn({2, 3, 5});
        const target_part part = flesh(60);
        user_data::blade_plans plans(weapon, part, book);
        user_data::blade_fight one(plans, user_data::song_plan(weapon, book, {0, 2}, 9, false), user_data::whetstone_use(plans.get_bar().end_of(plans.get_top()), 100));
        one.run();
        near(one.get_attacking() + one.get_songs().get_frames() + one.get_stopped(), user_data::fight_frames, 1e-3, "the frames of a fight");
        check(one.get_songs().get_replays() >= 3, "both songs are kept up");
    }

    void shares_within_limits() {
        // three of the first one and the time left for the second
        const std::vector<double> bag = user_data::best_shares({10, 3}, {{2, 1}, {1, 0}}, {10, 3});
        check(bag.size() == 2 && std::abs(bag.at(0) - 3) < 1e-9 && std::abs(bag.at(1) - 4) < 1e-9, "3 and 4");
        // the second choice gives nothing but fills what the first one takes
        const std::vector<double> rest = user_data::best_shares({10, 0}, {{1, 1}, {4, -2}}, {30, 0});
        check(std::abs(rest.at(0) - 10) < 1e-9 && std::abs(rest.at(1) - 20) < 1e-9, "10 shots and 20 frames of rest");
        try {
            static_cast<void>(user_data::best_shares({1}, {{-1}}, {5}));
            check(false, "a choice that costs nothing goes on forever");
        }
        catch (const std::invalid_argument&) {
            check(true, "a choice that costs nothing goes on forever");
        }
    }

    move_book book_of_shots() {
        return {{{"critical.better", 1.25}, {"critical.worse", 0.75}, {"shot.skill.0", 1.1F}, {"shot.skill.1", 1.3F}, {"shot.skill.2", 1.1F}}, {}, {}};
    }

    void one_shot() {
        const move_book book = book_of_shots();
        const auto of_bow = [](const int affinity, std::set<int> thresholds = {}) { return attacker(weapon_class::bow, 200, affinity, {}, std::nullopt, std::move(thresholds)); };
        const auto damage = [&](const attacker& weapon, const target_part& part, const user_data::shot_hit& one) {
            return user_data::shot_damage(weapon, part, one, damage_source::arrows, book).get_total();
        };
        const target_part part(0, 0, 45, 30, 0, 0, 0, 0);
        const user_data::shot_hit arrow(12, 1, 1.5, 1, std::nullopt, 0);
        near(damage(of_bow(0), part, arrow), 16, 0, "24, from the critical distance 36, 45 percent of it 16.2");
        near(damage(of_bow(100), part, arrow), 20, 0, "30, 45 and 20.25");
        near(damage(of_bow(-50), part, arrow), 0.5 * 16 + 0.5 * 12, 1e-9, "18, 27 and 12.15 every other time");
        near(damage(of_bow(0), part, {12, 1, 1, 1, std::nullopt, 0}), 10, 0, "10.8 from elsewhere");
        near(damage(of_bow(0), part, {12, 1, 1.5, 1.15F, std::nullopt, 0}), 18, 0, "a bowgun hits harder, 18.63");
        near(damage(of_bow(0), part, {12, 1, 1.5, 1, weapon_attribute::fire, 15}), 16 + 4, 0, "4.5 of the fire");
        near(damage(of_bow(0), part, {12, 1, 1.5, 1, weapon_attribute::poison, 15}), 16, 0, "a status does no damage");
        near(damage(of_bow(0), flesh(100), arrow), 1, 0, "a part that lets no shots through still takes 1");
        near(damage(of_bow(0), target_part(0, 0, 100, 0, 0, 0, 0, 0), {100, 1.7, 1.5, 1, std::nullopt, 0}), 255, 0, "a shot is never stronger than 255");
        near(damage(of_bow(0), part, {12, 1, 0.8F, 1, std::nullopt, 0}), 8, 0, "24 from far away are 19, 8.55");
        near(user_data::shot_skill(of_bow(0), 0, book), 1, 0, "no skill");
        near(user_data::shot_skill(of_bow(0, {ids::normal_up}), 0, book), 1.1F, 0, "Rapid and Normal");
        near(user_data::shot_skill(of_bow(0, {ids::normal_up}), 1, book), 1, 0, "Scatter has its own");
        near(user_data::shot_skill(of_bow(0, {ids::pellet_up}), 1, book), 1.3F, 0, "Scatter and Pellet");
        near(user_data::shot_skill(of_bow(0, {ids::pierce_up}), 2, book), 1.1F, 0, "Pierce");
        near(user_data::shot_skill(of_bow(0, {ids::every_shot_up}), 2, book), 1.1F, 0, "a skill for all of them");
    }

    using user_data::flight;
    using user_data::flight_kind;

    // 1.5 between the frames 7 and 15, gone after 32
    flight way_of(const flight_kind kind, const int hits, const double speed, const double angle = 0) {
        std::vector<double> radii = {30};
        if (kind == flight_kind::bursts) {
            radii = {300, 400, 500};
        }
        return {kind, hits, speed, 0.7, angle, {{7, 1}, {15, 1.5}, {32, 1}}, radii};
    }

    // how often it hits with the best aim at the part, 0 when it cannot be aimed there
    double most_hits(const std::vector<user_data::shot_aim>& aims) {
        double most = 0;
        for (const user_data::shot_aim& aim : aims) {
            double hits = 0;
            for (const user_data::aimed_hits& one : aim.get_hits()) {
                hits += one.get_count();
            }
            most = std::max(most, hits);
        }
        return most;
    }

    // two shots of the game frame by frame, a bullet with two pushes to the side and an arrow
    void shots_fly_as_in_the_game() {
        using user_data::point;
        struct measured {
            int frame;
            point place;
        };
        const auto flies = [](const std::string& name, const int seed, const user_data::flight_drift& drift, const point& from, const point& velocity, const std::vector<measured>& places) {
            user_data::flying_shot shot(from, velocity, drift, user_data::shot_chance(seed));
            int frame = 0;
            for (const measured& one : places) {
                while (frame < one.frame) {
                    shot.fly();
                    frame++;
                }
                for (std::size_t axis = 0; axis < one.place.size(); axis++) {
                    near(shot.get_place().at(axis), one.place.at(axis), 0.05, std::format("{} in frame {}, axis {}", name, frame, axis));
                }
            }
        };
        // Normal S Lv1 of Shooter's Barrel, which falls twice as far by chance and sways 4.3 times as much
        flies("Normal S Lv1", 37752, {0.5, 0.25 * 2, 12, 0.0035, 5 * 4.3, true}, {10110.94238, 93.14083, 7633.93799}, {124.74155, 0.01196, -0.20331},
              {{1, {10235.68359, 93.44610, 7633.73486}}, {7, {10984.12988, 102.10069, 7632.51611}}, {8, {11108.88281, 104.12021, 7640.56885}}, {11, {11483.12598, 111.11937, 7664.72607}},
               {12, {11607.86523, 113.09057, 7672.77783}}, {18, {12356.24121, 114.83394, 7721.08447}}, {19, {12480.56934, 113.03202, 7735.31445}}, {32, {14097.58984, 36.21709, 7920.39160}}});
        // an arrow of Pierce falls from the start, its fall is the measured one
        flies("an arrow", 42186, {0.68169, 0, 1, 0.0015, 0.9}, {10059.59007, 144.26266, 7589.44117}, {94.3794, 8.92938, -38.3216},
              {{1, {10153.96094, 152.62317, 7551.12305}}, {7, {10720.01270, 190.60284, 7321.28418}}, {8, {10814.35840, 194.70699, 7283.02295}}, {17, {11663.15039, 204.86166, 6938.80225}},
               {18, {11757.51074, 202.96577, 6900.76807}}, {32, {13077.72168, 112.27552, 6367.97607}}});
        // without a chance it is the average of all
        const user_data::flight_drift drift(0.5, 0.5, 12, 0.0035, 21.5);
        constexpr int seeds = 65536;
        constexpr int frames = 20;
        point sum{};
        for (int seed = 0; seed < seeds; seed += 7) {
            user_data::flying_shot shot({}, {125, 0, 0}, drift, user_data::shot_chance(seed));
            for (int frame = 0; frame < frames; frame++) {
                shot.fly();
            }
            sum = user_data::moved(sum, shot.get_place(), 7.0 / seeds);
        }
        user_data::flying_shot usual({}, {125, 0, 0}, drift);
        for (int frame = 0; frame < frames; frame++) {
            usual.fly();
        }
        near(usual.get_place().at(1), sum.at(1), 1.5, "the usual height");
        near(usual.get_place().at(2), 0, 1e-9, "the usual shot does not sway");
        // its 64 numbers go from -0.512 to 0.496, one frame of eight has one and the later ones have less time
        near(sum.at(2), 0.008 * drift.get_sway() * 209 / 8, 1.5, "to both sides nearly alike");
    }

    void skills_steady_the_shots() {
        using user_data::shell_deviation;
        const user_data::weapon_stats stats(weapon_class::light_bowgun, 100, 120, 0, 0, {}, std::nullopt, user_data::bowgun_stats(7, 4, {0, 10, 20, 30, 50}, {}, 0.8, 1.25, 1.5, 1.5, 2.8), {});
        const auto drift = [&](const std::set<int>& thresholds, const std::set<data_structures::bowgun_attachment>& attached, const double fall, const double sway, const std::string& what) {
            const user_data::bowgun_stats gun = *user_data::attacker_with(stats, thresholds, data_structures::bowgun_state(0, attached)).get_gun();
            near(gun.get_shot_fall(), fall, 1e-9, "how far shots fall " + what);
            near(gun.get_shot_sway(), sway, 1e-9, "how much shots sway " + what);
        };
        using enum data_structures::bowgun_attachment;
        drift({}, {}, 1.5, 2.8, "alone");
        drift({}, {silencer}, 1.5, 2.8, "with a silencer");
        drift({}, {long_barrel}, 1.3, 0.8, "with a barrel");
        drift({ids::deviation_down}, {}, 0.75, 0.84, "with Shell Deviation Down");
        drift({ids::deviation_up}, {}, 3, 8.4, "with Shell Deviation Up");
        // the game counts the one before the barrel and the other after it
        drift({ids::deviation_down}, {long_barrel}, 0.65, 0.24, "with Shell Deviation Down and a barrel");
        drift({ids::deviation_up}, {long_barrel}, 2.8, 6.4, "with Shell Deviation Up and a barrel");

        const user_data::flight way(user_data::flight_kind::ends, 1, 150, 0.7, 0, {{7, 1}, {20, 1.5}}, {30}, -10, {2, -0.25, 3, 0.005, 5});
        const user_data::flight bullet = user_data::ammo_flight({0, "", 10, std::nullopt, 0, false, way, std::nullopt, 1, 1, {}}, *stats.get_bowgun());
        check(bullet == user_data::flight(user_data::flight_kind::ends, 1, 120, 0.7, 0, {{8.75, 1}, {25, 1.5}}, {30}, -15, {2, -0.375, 3, 0.005, 14}), "what a bowgun does to its ammo");
        const move_book book({{"bow.arrow_speed.2", -20}, {"bow.arrow_spread.2", 0.5}, {"bow.arrow_fall.2", 0.3}, {"bow.arrow_fall_spread.2", 2}, {"bow.arrow_lift.2", 0.001}, {"bow.arrow_sway.2", 0.4},
                              {"precision.arrow_fall_down", 0.5}, {"precision.arrow_fall_up", 2}, {"precision.arrow_sway_down", 0.25}, {"precision.arrow_sway_up", 4}}, {}, {});
        const auto arrow_with = [&](const shell_deviation deviation) { return user_data::arrow_flight({10, way}, 2, deviation, book); };
        const auto expected = [&](const double fall_spread, const double sway) { return user_data::flight(user_data::flight_kind::ends, 1, 130, 0.7, 0, {{7, 1}, {20, 1.5}}, {30}, -5, {2.3, fall_spread, 3, 0.006, sway}); };
        check(arrow_with(shell_deviation::usual) == expected(-0.5, 2), "what the charge does to an arrow");
        check(arrow_with(shell_deviation::down) == expected(-0.25, 0.5), "and Shell Deviation Down");
        check(arrow_with(shell_deviation::up) == expected(-1, 8), "and Shell Deviation Up");
        check(user_data::deviation_with({ids::deviation_down}) == shell_deviation::down && user_data::deviation_with({ids::deviation_up}) == shell_deviation::up && user_data::deviation_with({ids::focus}) == shell_deviation::usual, "the skills by their thresholds");
        for (const weapon_class kind : {weapon_class::light_bowgun, weapon_class::heavy_bowgun, weapon_class::bow, weapon_class::hammer}) {
            const bool shoots = kind != weapon_class::hammer;
            check(user_data::changes_weapon(ids::deviation_down, kind) == shoots && user_data::changes_weapon(ids::deviation_up, kind) == shoots, "only shots deviate");
        }
    }

    // shot up at 45 degrees with 100 a frame
    void shots_get_as_high_as_they_fly() {
        const auto reach = [](const user_data::flight_drift& drift) { return user_data::reach_of(user_data::flight(user_data::flight_kind::ends, 1, 100, 1, 0, {{40, 1}}, {30}, 0, drift)); };
        near(reach({}), 2828, 0, "a straight one is the highest at its end");
        near(reach({1, 0, 1, 0, 0}), 2008, 0, "a slow fall takes 1 + 2 ... + 40");
        near(reach({3, 0, 1, 0, 0}), 798, 0, "a fast one is the highest in frame 23");
        near(reach({3, 0, 21, 0, 0}), 2198, 0, "one that falls late gets higher");
    }

    void shots_through_a_body() {
        using enum flight_kind;
        using user_data::aims_at;
        const target_part soft(0, 0, 100, 0, 0, 0, 0, 0);
        const target_part hard(0, 0, 10, 50, 0, 0, 0, 0);
        const user_data::body_sphere ball(0, 90, {0, 90, 0}, {0, 90, 0});
        // the hunter stands on the ground, also when nothing of the monster does
        const user_data::way up = user_data::ways_to({{0, 90, {0, 600, 0}, {0, 600, 0}}}, 4, {0}).front();
        near(up.direction.at(1) / std::hypot(up.direction.at(0), up.direction.at(2)), (600 - 120) / 690.0, 1e-9, "a shot at a flying monster goes up");
        const auto on_ball = [&](const flight& one) { return aims_at({ball}, {soft}, {{one, 10}}).at(0); };
        check(most_hits(on_ball(way_of(ends, 1, 190))) == 1, "one hit of a shot that ends");
        // 240 through the middle of the ball: after the hit 130 and 91 without another one, one of seven times the ball is still there
        near(most_hits(on_ball(way_of(goes_through, 5, 130))), 1 + 37 / 256.0, 1e-9, "a small monster does not take a whole Pierce");
        check(on_ball(way_of(goes_through, 5, 130)).front().get_hits().front().get_power() == 1.5, "from the critical distance");
        // chance makes it 90 to 130 fast and the hunter aims for 110: in frame 9 of 256 shots 121 are slow enough to hit twice
        const flight by_chance(goes_through, 5, 130, 0.7, 0, {{7, 1}, {15, 1.5}, {32, 1}}, {30}, -40);
        near(most_hits(on_ball(by_chance)), 1 + 121 / 256.0, 1e-9, "a slower one hits more often");
        // a small one is easily missed
        const user_data::body_sphere head(0, 20, {0, 90, 0}, {0, 90, 0});
        const flight far_away(ends, 1, 120, 1, 0, {{14, 1}, {20, 1.5}, {32, 1}}, {30});
        const auto on_head = [&](const user_data::flight_drift& drift) { return most_hits(aims_at({head}, {soft}, {{far_away.drifting(drift), 10}}).at(0)); };
        near(on_head({}), 1, 1e-9, "a straight shot always hits a small part");
        near(on_head({3, 0, 1, 0.003, 0}), 1, 0.15, "the hunter aims higher for one that falls");
        const double swaying = on_head({0, 0, 0, 0, 40});
        const double steadied = on_head({0, 0, 0, 0, 40 * user_data::deviation_rules::sway_down});
        check(swaying < 0.7 && steadied > swaying + 0.1 && steadied < 1, std::format("Shell Deviation Down helps on a small part: {} and {}", swaying, steadied));
        const double thrown = most_hits(on_ball(way_of(bounces, 4, 190)));
        check(thrown >= 1 && thrown <= 2, "a shot that ends deep in a ball hits it once more on its slow way out");
        near(most_hits(on_ball(way_of(bursts, 3, 80))), 3, 1e-9, "pellets spread around a small monster");

        const user_data::body_sphere tail(1, 90, {0, 90, 200}, {0, 90, 1400});
        const auto along = aims_at({ball, tail}, {soft, hard}, {{way_of(goes_through, 5, 130), 10}});
        near(most_hits(along.at(0)), 5, 1e-9, "all of it along a long one");
        check(!along.at(1).empty(), "from the other side the tail is first");
        double soft_hits = 0;
        for (const user_data::aimed_hits& one : along.at(0).front().get_hits()) {
            soft_hits += one.get_part() == 0 ? one.get_count() : 0;
        }
        check(soft_hits < 3, "the rest of it lands on the tail");

        // the game takes the first in its list, not the nearest
        const user_data::body_sphere inside(1, 60, {0, 90, 0}, {0, 90, 0});
        check(aims_at({ball, inside}, {soft, hard}, {{way_of(ends, 1, 190), 10}}).at(1).empty(), "the part below another one is out of reach");
        check(!aims_at({inside, ball}, {hard, soft}, {{way_of(ends, 1, 190), 10}}).at(1).empty(), "before it in the list it is not");

        const std::vector<user_data::flying_piece> fan = {{way_of(ends, 1, 100, -16), 5}, {way_of(ends, 1, 100, 16), 5}, {way_of(ends, 1, 100), 6}};
        double critical = 0;
        for (const user_data::shot_aim& aim : aims_at({ball}, {soft}, fan).at(0)) {
            for (const user_data::aimed_hits& one : aim.get_hits()) {
                critical += one.get_arrow() < 2 && one.get_power() > 1 ? one.get_count() : 0;
            }
        }
        check(critical == 0, "at the critical distance the arrows of Scatter pass by a small one");
        const user_data::body_sphere wall(0, 90, {0, 90, -900}, {0, 90, 900});
        near(most_hits(aims_at({wall}, {soft}, fan).at(0)), 3, 1e-9, "a long one takes them all");
        bool all_critical = false;
        for (const user_data::shot_aim& aim : aims_at({wall}, {soft}, fan).at(0)) {
            double from_there = 0;
            for (const user_data::aimed_hits& one : aim.get_hits()) {
                from_there += one.get_power() > 1 ? one.get_count() : 0;
            }
            all_critical |= std::abs(from_there - 3) < 1e-9;
        }
        check(all_critical, "also from the critical distance");
        // 930 along it: five hits take 221 + 155 + 108 + 76, slower only once it would be 221 + 3 * 273
        const user_data::body_sphere trunk(0, 90, {0, 90, -345}, {0, 90, 345});
        const flight slowed = way_of(goes_through, 5, 130);
        const flight steady(goes_through, 5, 130, 1, 0, slowed.get_ranges(), slowed.get_radii());
        near(most_hits(aims_at({trunk}, {soft}, {{slowed, 10}}).at(0)), 5, 1e-9, "slower after a hit it stays in longer");
        near(most_hits(aims_at({trunk}, {soft}, {{steady, 10}}).at(0)), 3, 0.5, "as fast as before it is through sooner");

        const std::vector<user_data::shot_aim> blasts = aims_at({ball, tail}, {soft, hard}, {{way_of(ends, 1, 150), 3}}, user_data::blast(20, 0, 1, 100)).at(1);
        check(!blasts.empty() && blasts.front().get_blast().size() == 1, "an explosion lands on one part");
        check(on_ball(way_of(ends, 1, 150)).front().get_blast().empty(), "no explosion without a radius");
    }

    void threads_share_their_work() {
        constexpr std::size_t pieces = 40;
        user_data::shared_work work(pieces);
        std::array<std::atomic<int>, pieces> done{};
        std::atomic<int> inside = 0;
        std::atomic<bool> together = false;
        std::atomic<int> too_early = 0;
        const auto given_up = std::chrono::steady_clock::now() + std::chrono::seconds(10);
        {
            std::vector<std::jthread> threads;
            for (int number = 0; number < 4; number++) {
                threads.emplace_back([&] {
                    work.join([&](const std::size_t piece) {
                        inside++;
                        // the first ones wait for a second thread, alone they would give up
                        while (!together && std::chrono::steady_clock::now() < given_up) {
                            together = together || inside > 1;
                            std::this_thread::yield();
                        }
                        inside--;
                        done.at(piece)++;
                    });
                    too_early += std::ranges::all_of(done, [](const std::atomic<int>& times) { return times == 1; }) ? 0 : 1;
                });
            }
        }
        check(together, "several threads work at once");
        check(too_early == 0, "everyone gets the whole work, each piece done once");
        work.join([&](const std::size_t piece) { done.at(piece)++; });
        check(std::ranges::all_of(done, [](const std::atomic<int>& times) { return times == 1; }), "who comes later does nothing");

        user_data::shared_work failing(3);
        int failures = 0;
        for (int time = 0; time < 2; time++) {
            try {
                failing.join([](const std::size_t piece) {
                    if (piece == 1) {
                        throw std::runtime_error("one piece");
                    }
                });
            }
            catch (const std::runtime_error&) {
                failures++;
            }
        }
        check(failures == 2, "everyone hears of a failure");
    }

    // the same aims, however many threads ask for them at once
    void threads_find_the_same_aims() {
        const std::vector<target_part> parts = {{0, 0, 100, 0, 0, 0, 0, 0}, {0, 0, 10, 50, 0, 0, 0, 0}};
        const std::vector<user_data::body_sphere> body = {{0, 90, {0, 90, 0}, {0, 90, 0}}, {1, 40, {0, 60, 100}, {0, 60, 300}}};
        const std::vector<user_data::flying_piece> shot = {{way_of(flight_kind::goes_through, 5, 130), 10}};
        const auto numbers_of = [](const std::vector<std::vector<user_data::shot_aim>>& all) {
            std::vector<double> out;
            for (const std::vector<user_data::shot_aim>& aims : all) {
                out.push_back(static_cast<double>(aims.size()));
                for (const user_data::aimed_hits& hits : aims | std::views::transform(&user_data::shot_aim::get_hits) | std::views::join) {
                    out.insert(out.end(), {static_cast<double>(hits.get_part()), hits.get_power(), hits.get_count()});
                }
            }
            return out;
        };
        const auto expected = user_data::aims_at(body, parts, shot);
        const user_data::aim_search search(body, parts, shot, {});
        std::atomic<int> same = 0;
        {
            std::vector<std::jthread> threads;
            for (int number = 0; number < 8; number++) {
                threads.emplace_back([&] { same += numbers_of(search.found()) == numbers_of(expected) ? 1 : 0; });
            }
        }
        check(!expected.at(0).empty() && !expected.at(1).empty(), "both parts can be hit");
        check(same == 8, "every thread gets the same aims");
    }

    // the shares are from a calculation of its own with 2000 throws in each direction
    void bombs_beside_a_body() {
        const user_data::bomb_flight bomb(8, -6, 2, 0.9, 0.25, 15, 30);
        struct thrown {
            double radius;
            user_data::point from;
            double touched;
            double from_ground;
        };
        for (const thrown& one : {thrown{90, {0, 120, 85}, 0.3095, 0.3435}, thrown{300, {0, 120, 240}, 0.4685, 0.268}}) {
            const user_data::body_sphere ball(1, one.radius, {0, one.radius, 0}, {0, one.radius, 0});
            double touched = 0;
            double from_ground = 0;
            constexpr int throws = 200;
            for (int number = 0; number < throws; number++) {
                const user_data::bomb_share share = user_data::land_bombs(bomb, 200, {ball}, one.from, (number + 0.5) / throws);
                touched += share.touched.contains(1) ? share.touched.at(1) / throws : 0;
                from_ground += share.from_ground / throws;
            }
            near(touched, one.touched, 0.01, std::format("so many bombs touch a ball of {}", one.radius));
            near(from_ground, one.from_ground, 0.01, std::format("so many reach a ball of {} from the ground", one.radius));
        }
        const user_data::body_sphere high(0, 90, {0, 600, 0}, {0, 600, 0});
        check(user_data::land_bombs(bomb, 200, {high}, {0, 600, 90}, 0.1).from_ground == 0, "nothing on the ground reaches a flying monster");

        const target_part soft(0, 0, 100, 0, 0, 0, 0, 0);
        const user_data::body_sphere ball(0, 90, {0, 90, 0}, {0, 90, 0});
        const std::vector<user_data::shot_aim> aims = user_data::aims_at({ball}, {soft}, {{way_of(flight_kind::ends, 1, 150), 6}}, user_data::blast(32, 2, 3, 200, 0, bomb)).at(0);
        double most = 0;
        for (const user_data::shot_aim& aim : aims) {
            most = std::max(most, (aim.get_blast().contains(0) ? aim.get_blast().at(0) : 0) + aim.get_from_ground());
        }
        check(most > 0.5 && most < 0.9, std::format("a small monster does not take every bomb of Clust S, at best {}", most));
    }

    void shells_beside_the_lance() {
        const user_data::shell_shape thrust(40, 40, 220);
        const user_data::body_sphere ball(1, 60, {0, 60, 0}, {0, 60, 0});
        const user_data::body_sphere behind(0, 60, {0, 60, 200}, {0, 60, 200});
        using reached = std::vector<std::set<std::size_t>>;
        check(user_data::parts_of_shells({ball}, 2, thrust, {{120, 150, 150}}) == reached{{}, {1}}, "one ball takes the lance and the shell");
        check(user_data::parts_of_shells({behind, ball}, 2, thrust, {{45, 150, 400}}).at(1) == std::set<std::size_t>{0, 1}, "a long shell goes on to the part behind, but not from the side");
        check(user_data::parts_of_shells({behind, ball}, 2, thrust, {{200, 180, 180}}).at(1).contains(0), "a wide shell reaches both, the game takes the first in its list");
        check(user_data::parts_of_shells({ball, behind}, 2, thrust, {{200, 180, 180}}).at(1) == std::set<std::size_t>{1}, "the other way round it stays on the part");
        check(user_data::parts_of_shells({ball}, 2, thrust, {{1, -500, -500}, {45, 150, 400}}).at(1) == std::set<std::size_t>{1}, "the second shape hits when the first one has not");
        check(user_data::parts_of_shells({ball}, 2, thrust, {{1, -500, -500}}).at(1).empty(), "a shell behind the hunter hits nothing");
        check(user_data::parts_of_shells({behind, ball}, 2, thrust, {thrust, {45, 150, 400}}).at(1) == std::set<std::size_t>{1}, "one hit is all of a shell");
    }

    // the coarse search puts part 0 ahead of the better ones by a few percent
    // a monster of so many soft parts that moves
    user_data::target moving(const std::size_t parts, user_data::body_motion motion, const double part_health = 1, const double damage = 1) {
        std::vector<user_data::rank_effect> ranks = {{user_data::hunt_rank::g, damage, part_health, std::make_shared<const user_data::body_motion>(std::move(motion))}};
        return {"", std::vector(parts, flesh(100, 100)), std::nullopt, 0, {}, std::move(ranks)};
    }

    using lows = std::vector<std::optional<int>>;
    using user_data::fight_phase;

    void targets_that_move() {
        using user_data::aim_option;
        const auto rates_of = [](const user_data::target_choice& choice, const std::function<double(const aim_option&)>& rate) {
            std::vector<double> out;
            for (const aim_option& one : choice.get_options()) {
                out.push_back(rate(one));
            }
            return out;
        };
        // it stands still
        const user_data::target_choice still({"", {flesh(10), flesh(20)}, std::nullopt}, {100, 200}, true);
        check(still.get_options() == std::vector<aim_option>{{0, 0}, {1, 0}}, "every part on the ground");
        check(user_data::target_choice({"", {flesh(10).raised_to(150), flesh(20).raised_to(250)}, std::nullopt}, {100, 200}, true).get_options() == std::vector<aim_option>{{0, 100}}, "a part that stands high");
        const user_data::chosen_shares second = still.best(std::vector{1.0, 2.0});
        check(second.get_rate() == 2 && second.get_shares() == std::vector<double>{0, 1}, "the softer part all the time");

        // a leg with 1 a frame, a head with 2 too high for the blade, down for 200 frames after 100 damage to the leg
        const user_data::body_motion falls({{1, true, lows{0, 400}}}, {{0, 100, 200, {{1, true, lows{std::nullopt, 0}}}}});
        const user_data::target_choice choice(moving(2, falls), {100, 227}, true);
        check(choice.get_options() == std::vector<aim_option>{{0, 0}, {1, 0}}, "the head in the air is no target");
        const user_data::chosen_shares both = choice.best(std::vector{1.0, 2.0});
        near(both.get_rate(), 5.0 / 3, 1e-12, "a third of the time on the leg, two on the head");
        near(both.get_shares().at(0), 1.0 / 3, 1e-12, "the leg");
        near(both.get_shares().at(1), 2.0 / 3, 1e-12, "the head");
        near(user_data::target_choice(moving(2, falls, 1, 0.5), {100, 227}, true).best(std::vector{1.0, 2.0}).get_rate(), (1 + 0.5 * 2 * 2) / (1 + 0.5 * 2), 1e-12, "half the damage takes as long");
        near(user_data::target_choice(moving(2, falls, 2), {100, 227}, true).best(std::vector{1.0, 2.0}).get_rate(), (1 + 0.5 * 2 * 2) / (1 + 0.5 * 2), 1e-12, "twice the health of the parts");

        // half of what the leg takes is poison, which never brings it down
        const user_data::chosen_shares poisoned = choice.best(std::vector{1.0, 2.0}, std::vector{0.5, 2.0});
        near(poisoned.get_rate(), 1.5, 1e-12, "poison does not break a part");
        near(poisoned.get_shares().at(0), 0.5, 1e-12, "the leg takes twice as long with poison");

        // the health of the parts is counted by other parts than those that let the damage through
        const auto counted = [&](std::vector<int> of_leg) {
            std::vector<user_data::body_sphere> body = {{1, 10, {0, 0, 90}, {0, 0, 90}, 0}};
            for (const int one : of_leg) {
                body.emplace_back(0, 10, user_data::point{}, user_data::point{}, one);
            }
            const user_data::body_motion trips({{1, true, lows{0, 400}}}, {{7, 100, 200, {{1, true, lows{std::nullopt, 0}}}}});
            const user_data::target one("", std::vector(2, flesh(100, 100)), std::nullopt, 0, std::move(body), {{user_data::hunt_rank::g, 1, 1, std::make_shared<const user_data::body_motion>(trips)}});
            return user_data::target_choice(one, {100, 227}, true).best(std::vector{1.0, 2.0}).get_rate();
        };
        near(counted({7}), 5.0 / 3, 1e-12, "the leg wears down part 7");
        near(counted({3}), 1, 1e-12, "the leg wears down a part that does not react");
        near(counted({3, 7}), 1.5, 1e-12, "half of the leg wears down part 7");

        // far away for a quarter of the time, half of it under the ground
        const user_data::body_motion runs({{0.5, true, lows{0}}, {0.25, false, lows{0}}, {0.25, true, lows{std::nullopt}}}, {});
        near(user_data::target_choice(moving(1, runs), {100}, true).best(std::vector{4.0}).get_rate(), 2, 1e-12, "a blade has to be near");
        near(user_data::target_choice(moving(1, runs), {100}, false).best(std::vector{4.0}).get_rate(), 3, 1e-12, "a shot does not");
        check(user_data::target_choice(moving(1, falls), {}, true).get_options().empty(), "a weapon without attacks has no targets");

        // heights with the same attacks are one option
        const user_data::body_motion steps({{0.25, true, lows{-20}}, {0.25, true, lows{99}}, {0.25, true, lows{100}}, {0.25, true, lows{199}}}, {});
        check(user_data::target_choice(moving(1, steps), {200, 100}, true).get_options() == std::vector<aim_option>{{0, 0}, {0, 100}}, "what an attack to 100 reaches begins below it");
        const auto options_at = [&](const int low) { return user_data::target_choice(moving(1, user_data::body_motion({{1, true, lows{low}}}, {})), {200, 100}, true).get_options(); };
        check(options_at(100) == std::vector<aim_option>{{0, 100}} && options_at(99) == std::vector<aim_option>{{0, 0}}, "an attack to 100 misses what begins there");
        check(options_at(200).empty() && options_at(199) == std::vector<aim_option>{{0, 100}}, "nothing reaches what begins at the highest reach");

        // every choice there is, for small fights
        std::mt19937 random(66);
        const auto roll = [&](const int most) { return static_cast<int>(random() % static_cast<unsigned int>(most)); };
        const std::vector<int> reaches = {100, 200, 300};
        const std::vector<std::optional<int>> heights = {0, 50, 120, 150, 250, 350, std::nullopt};
        for (int round = 0; round < 500; round++) {
            constexpr std::size_t parts = 3;
            const auto stances = [&] {
                std::vector<user_data::body_stance> out;
                const double share = (1 + roll(9)) / 10.0;
                for (const double one : {share, 1 - share}) {
                    lows low;
                    for (std::size_t part = 0; part < parts; part++) {
                        low.push_back(heights.at(static_cast<std::size_t>(roll(static_cast<int>(heights.size())))));
                    }
                    out.emplace_back(one, roll(5) > 0, std::move(low));
                }
                return out;
            };
            std::vector<user_data::part_break> breaks;
            for (std::size_t part = 0; part < parts; part++) {
                if (roll(3) > 0) {
                    breaks.emplace_back(part, 50 + roll(300), 30 + roll(300), stances());
                }
            }
            const user_data::body_motion motion(stances(), breaks);
            const user_data::target_choice one(moving(parts, motion), reaches, true);
            const std::vector<double> rates = rates_of(one, [&](const aim_option&) { return (1 + roll(40)) / 10.0; });
            std::vector<double> to_parts;
            for (const double rate : rates) {
                to_parts.push_back(rate * roll(5) / 4);
            }
            const auto rate_at = [&](const std::vector<double>& of, const user_data::body_stance& stance, const std::size_t part) -> std::optional<double> {
                const std::optional<int> low = stance.low_of(part);
                if (!stance.is_near() || !low || *low >= 300) {
                    return std::nullopt;
                }
                const aim_option wanted(part, *low / 100 * 100);
                return of.at(static_cast<std::size_t>(std::ranges::find(one.get_options(), wanted) - one.get_options().begin()));
            };
            double most = 0;
            for (std::size_t first = 0; first <= parts; first++) {
                for (std::size_t other = 0; other <= parts; other++) {
                    double damage = 0;
                    double frames = 1;
                    for (const auto& [stance, part] : {std::pair(motion.get_stances().at(0), first), std::pair(motion.get_stances().at(1), other)}) {
                        const std::optional<double> hit = part < parts ? rate_at(rates, stance, part) : std::nullopt;
                        if (!hit) {
                            continue;
                        }
                        damage += stance.get_share() * *hit;
                        const auto down = std::ranges::find(breaks, part, &user_data::part_break::get_part);
                        if (down != breaks.end()) {
                            const double lying = stance.get_share() * *rate_at(to_parts, stance, part) * down->get_frames() / down->get_health();
                            frames += lying;
                            for (const user_data::body_stance& low : down->get_stances()) {
                                double best = 0;
                                for (std::size_t target = 0; target < parts; target++) {
                                    best = std::max(best, rate_at(rates, low, target).value_or(0));
                                }
                                damage += lying * low.get_share() * best;
                            }
                        }
                    }
                    most = std::max(most, damage / frames);
                }
            }
            const user_data::chosen_shares found = one.best(rates, to_parts);
            near(found.get_rate(), most, 1e-9, std::format("fight {}", round));
            if (!rates.empty()) {
                std::vector<double> better = rates;
                better.at(static_cast<std::size_t>(roll(static_cast<int>(rates.size())))) += roll(30) / 10.0;
                check(one.best(better, to_parts).get_rate() >= found.get_rate() - 1e-12, std::format("more damage to one target does no less in fight {}", round));
            }
            double sum = 0;
            double time = 0;
            for (std::size_t option = 0; option < rates.size(); option++) {
                sum += found.get_shares().at(option) * rates.at(option);
                time += found.get_shares().at(option);
            }
            check(std::abs(sum - most) < 1e-9 && time < 1 + 1e-9, std::format("the shares of fight {} add up to {}", round, sum));
        }
    }

    // what the answers to an attack take in the game, the whetstone 90 frames for 150 units
    move_book answer_book() {
        std::map<std::string, double, std::less<>> values = {{"dodge.safe", 6}, {"dodge.safe_1", 4}, {"dodge.safe_2", 6}, {"dodge.frames", 29}, {"hop.frames", 22}, {"guard.less_1", -10}, {"guard.less_2", -20}, {"guard.more_1", 10}, {"guard.more_2", 20},
                                                             {"guard.wear.0", -1}, {"guard.wear.1", -2}, {"guard.wear.2", -10}, {"hurt.light_push", 11}, {"hurt.1.light.2", 13}, {"hurt.1.light.7", 15}, {"hurt.1", 50}, {"hurt.2", 120}, {"hurt.3", 161}, {"hurt.5", 80}, {"hurt.6", 41}, {"hurt.7", 84},
                                                             {"hurt.19", 80}, {"hurt.20", 40}, {"hurt.22", 103}, {"hurt.23", 148}, {"hurt.24", 193}, {"hurt.25", 238}, {"sharpen.restored", 150}, {"sharpen.skip_from", 98}, {"sharpen.skip_to", 238},
                                                             {"stamina.dodge", -75}, {"stamina.back", 2}, {"stamina.constitution_1", 1.2}, {"stamina.constitution_2", 1.35},
                                                             {"potion.health", 50}, {"potion.frames", 104}, {"potion.speed_quick", 4}, {"potion.hands.1", 56}, {"potion.hands.2", 40}, {"potion.hands.3", 44}};
        struct shield {
            int kind;
            int light;
            int hard;
            std::array<double, 3> frames;
        };
        for (const auto& [kind, light, hard, frames] : {shield{0, 15, 40, {10, 16, 52}}, shield{1, 15, 15, {33, 0, 66}}, shield{3, 40, 50, {10, 20, 44}}, shield{4, 21, 21, {20, 0, 67}}, shield{9, 40, 50, {10, 20, 44}}}) {
            values.emplace(std::format("guard.light.{}", kind), light);
            values.emplace(std::format("guard.hard.{}", kind), hard);
            for (std::size_t far = 0; far < frames.size(); far++) {
                if (frames.at(far) > 0) {
                    values.emplace(std::format("guard.frames.{}.{}", kind, far), frames.at(far));
                }
            }
        }
        std::vector<user_data::weapon_move> moves;
        moves.emplace_back("draw", "", 0, false, std::vector<user_data::move_hit>{}, std::vector<user_data::move_next>{});
        moves.emplace_back("sharpen", "", 0, false, std::vector<user_data::move_hit>{}, std::vector<user_data::move_next>{{0, 180, 0, 0, 0}});
        return {std::move(values), {}, {{weapon_class::great_sword, std::move(moves)}}};
    }

    void answers_to_an_attack() {
        using user_data::attack_contact;
        const move_book book = answer_book();
        const auto hunter = [](const weapon_class kind, std::set<int> skills = {}) { return attacker(kind, 200, 0, {}, std::nullopt, std::move(skills)); };
        const auto frames = [&](const attacker& one, const attack_contact& contact) { return user_data::cheapest_answer(one, contact, book).frames; };
        const attacker hammer = hunter(weapon_class::hammer);
        // it knocks the hunter over, so far from everywhere that nobody walks away
        const auto blow = [](const double length, const int push = 30) { return attack_contact(2, push, false, length, std::nullopt, 1); };

        near(frames(hammer, blow(6)), 29, 0, "a dodge through a short attack");
        near(frames(hammer, blow(7)), 120, 0, "the dodge is over too soon");
        near(frames(hunter(weapon_class::hammer, {ids::evade_1}), blow(10)), 29, 0, "Evade +1");
        near(frames(hunter(weapon_class::hammer, {ids::evade_1}), blow(11)), 120, 0, "longer than Evade +1");
        near(frames(hunter(weapon_class::hammer, {ids::evade_2}), blow(12)), 29, 0, "Evade +2");
        near(frames(hunter(weapon_class::hammer, {ids::evade_2}), blow(13)), 120, 0, "longer than Evade +2");
        near(frames(hunter(weapon_class::gunlance), {2, 90, true, 6, std::nullopt, 1}), 22, 0, "a hop is shorter");

        const auto lance = [&](std::set<int> skills, const int push) { return frames(hunter(weapon_class::lance, std::move(skills)), blow(40, push)); };
        near(lance({}, 39), 10, 0, "a lance holds a weak push");
        near(lance({}, 40), 20, 0, "a lance against 40");
        near(lance({}, 49), 20, 0, "a lance against 49");
        near(lance({}, 50), 44, 0, "a lance against 50");
        near(lance({ids::guard_1}, 40), 10, 0, "Guard +1");
        near(lance({ids::guard_1}, 60), 44, 0, "Guard +1 takes 10");
        near(lance({ids::guard_2}, 60), 20, 0, "Guard +2 takes 20");
        near(lance({ids::guard_minus_1}, 30), 20, 0, "Guard -1");
        near(lance({ids::guard_minus_2}, 30), 44, 0, "Guard -2");
        near(frames(hunter(weapon_class::sword_and_shield), blow(40, 20)), 20, 0, "the shield of a sword");
        near(frames(hunter(weapon_class::sword_and_shield), blow(40, 21)), 67, 0, "the shield of a sword moves far");
        near(frames(hunter(weapon_class::long_sword), blow(40, 1)), 120, 0, "a Long Sword has no guard");

        const attack_contact beam(2, 30, true, 40, std::nullopt, 1);
        near(frames(hunter(weapon_class::lance), beam), 120, 0, "nothing holds it without Guard Inc");
        near(frames(hunter(weapon_class::lance, {ids::guard_inc}), beam), 10, 0, "Guard Inc");

        const user_data::answer heavy = user_data::cheapest_answer(hunter(weapon_class::great_sword), blow(40, 40), book);
        check(heavy.frames == 52 && heavy.sharpness == 10, "a Great Sword loses its edge");
        const user_data::answer lighter = user_data::cheapest_answer(hunter(weapon_class::great_sword, {ids::guard_1}), blow(40, 40), book);
        check(lighter.frames == 16 && lighter.sharpness == 2, "less of it with Guard +1");
        check(user_data::cheapest_answer(hunter(weapon_class::great_sword, {ids::sharp_sword}), blow(40, 40), book).sharpness == 5, "half of it with Sharp Sword");
        check(user_data::cheapest_answer(hunter(weapon_class::great_sword), {22, 40, false, 40, std::nullopt, 1}, book).sharpness == 0, "a roar does not wear a blade");
        // 16 frames and 2 units of 90 / 150 against 29 of the dodge
        near(user_data::cheapest_answer(hunter(weapon_class::great_sword), blow(6, 39), book).frames, 16, 0, "the guard is shorter than the dodge");

        const auto gun = [](const bool shield, std::set<int> skills = {}) { return attacker(weapon_class::heavy_bowgun, 200, 0, {}, std::nullopt, std::move(skills)).with_gun({0, 0, {}}, false, shield); };
        near(frames(gun(false), blow(40, 10)), 120, 0, "a bowgun has no shield");
        near(frames(gun(true), blow(40, 14)), 33, 0, "the shield of a bowgun");
        near(frames(gun(true, {ids::guard_2}), blow(40, 15)), 66, 0, "Guard does nothing for a bowgun");

        near(frames(hammer, {2, 30, false, 40, 184, 1}), 60, 1e-9, "away and back");
        near(frames(hammer, {2, 30, false, 119, 184, 1}), 120, 0, "it takes longer than to get up");
        near(frames(hammer, {1, 10, false, 40, std::nullopt, 1}), 13, 0, "a light blow");
        near(frames(hammer, {1, 11, false, 40, std::nullopt, 1}), 50, 0, "a blow that pushes");
        near(frames(hunter(weapon_class::long_sword), {1, 10, false, 40, std::nullopt, 1}), 15, 0, "a light blow against a Long Sword");
        near(frames(hammer, {18, 10, false, 40, std::nullopt, 1}), 13, 0, "a blow the game treats like a light one");
        near(frames(hammer, {3, 30, false, 40, std::nullopt, 1}), 161, 0, "a blow that throws the hunter high");
        near(frames(hammer, {4, 30, false, 40, std::nullopt, 1}), 161, 0, "and the other one");

        struct shout {
            int kind;
            double without;
            std::set<int> spared; // each skill is enough
        };
        const std::set<int> all = {ids::low_wind, ids::high_wind, ids::dragon_wind, ids::quake, ids::earplug, ids::high_grade_earplug};
        for (const shout& one : std::vector<shout>{{5, 80, {ids::high_wind, ids::dragon_wind}}, {6, 41, {ids::low_wind, ids::high_wind, ids::dragon_wind}}, {7, 84, {ids::dragon_wind}}, {19, 80, {ids::quake}}, {20, 40, {ids::quake}},
                                                {22, 103, {ids::earplug, ids::high_grade_earplug}}, {25, 238, {ids::earplug, ids::high_grade_earplug}}, {26, 103, {ids::high_grade_earplug}}, {27, 148, {ids::high_grade_earplug}},
                                                {28, 193, {ids::high_grade_earplug}}, {29, 238, {ids::high_grade_earplug}}, {30, 238, {ids::high_grade_earplug}}}) {
            const attack_contact contact(one.kind, 10, false, 300, std::nullopt, 1);
            near(frames(hammer, contact), one.without, 0, std::format("kind {} without a skill", one.kind));
            for (const int skill : all) {
                near(frames(hunter(weapon_class::hammer, {skill}), contact), one.spared.contains(skill) ? 0 : one.without, 0, std::format("kind {} with {}", one.kind, skill));
            }
        }

        // ten dodges and five falls in 9000 frames
        const std::vector<attack_contact> fight = {{2, 30, false, 6, std::nullopt, 10}, {2, 30, false, 40, std::nullopt, 5}};
        near(user_data::lost_share(hammer, fight, book), (10 * 29 + 5 * 120) / 9000.0, 1e-12, "the lost time");
        near(user_data::lost_share(hammer, {}, book), 0, 0, "nothing attacks");
        near(user_data::lost_share(hammer, std::vector<attack_contact>{{2, 30, false, 40, std::nullopt, 1000}}, book), 0.9, 0, "some time is always left");
        // 10 units take 6 frames of a whetstone, 3 when it is twice as good
        near(user_data::lost_share(hunter(weapon_class::great_sword), std::vector{blow(40, 40)}, book), (52 + 10 * 90 / 150.0) / 9000, 1e-12, "the whetstone for a guard");
        // a bow waits until the stamina is back
        near(user_data::lost_share(hunter(weapon_class::bow), std::vector{blow(6)}, book), (29 + 75 / 2.0) / 9000, 1e-12, "the stamina of an archer");
        near(user_data::lost_share(hunter(weapon_class::bow, {ids::constitution_2}), std::vector{blow(6)}, book), (29 + 38 / 2.0) / 9000, 1e-12, "half of it with Constitution +2");
    }

    void health_takes_time() {
        using user_data::attack_contact;
        const move_book book = answer_book();
        // half of the might gets through a defence of 80
        const auto hunter = [](const weapon_class kind, std::set<int> skills = {}, const int defence = 80) { return attacker(kind, 200, 0, {}, std::nullopt, std::move(skills)).with_defence(defence); };
        const auto blow = [](const double might, const double length = 40, const int push = 30) { return attack_contact(2, push, false, length, std::nullopt, 1, might); };
        const auto health = [&](const attacker& one, const attack_contact& contact, const double strength = 1) { return user_data::cheapest_answer(one, contact, book, strength).health; };
        const attacker hammer = hunter(weapon_class::hammer);
        near(health(hammer, blow(40)), 20, 1e-9, "a blow against a defence of 80");
        near(health(hunter(weapon_class::hammer, {}, 0), blow(40)), 40, 1e-9, "a blow against no defence");
        near(health(hunter(weapon_class::hammer, {}, 240), blow(40)), 10, 1e-9, "a blow against a defence of 240");
        near(health(hammer, blow(40), 2.5), 50, 1e-9, "a blow of a stronger monster");
        near(health(attacker(weapon_class::hammer, 200, 0, {}, std::nullopt, {}), blow(40)), 0, 0, "nobody knows the defence");
        near(health(hammer, blow(40, 6)), 0, 0, "a dodge costs no health");
        near(health(hunter(weapon_class::hammer, {ids::high_grade_earplug}), {22, 10, false, 40, std::nullopt, 1, 40}), 0, 0, "nor does what a skill spares");

        // a shield that holds takes everything, one that moves the most lets a quarter through
        near(health(hunter(weapon_class::lance), blow(40, 40, 49)), 0, 0, "a lance holds 49");
        near(health(hunter(weapon_class::lance), blow(40, 40, 50)), 5, 1e-9, "a quarter gets through against 50");
        near(health(hunter(weapon_class::lance, {ids::guard_inc}), {2, 10, true, 40, std::nullopt, 1, 40}), 5, 1e-9, "a quarter gets through with Guard Inc");
        const attacker gun = hunter(weapon_class::heavy_bowgun).with_gun({0, 0, {}}, false, true);
        near(health(gun, blow(40, 40, 14)), 0, 0, "the shield of a bowgun holds");
        near(health(gun, blow(40, 40, 15)), 10, 1e-9, "half gets through the shield of a bowgun");

        // a potion for 50 takes 104 frames, and 40 more to put the hammer away
        const auto lost = [&](const attacker& one, const attack_contact& contact) { return user_data::lost_share(one, std::vector{contact}, book) * 9000; };
        near(lost(hammer, blow(40)), 120 + 20 / 50.0 * (104 + 40), 1e-9, "the fall and the potion");
        near(lost(hunter(weapon_class::hammer, {ids::quick_eating}), blow(40)), 120 + 20 / 50.0 * (52 + 40), 1e-9, "Quick Eating drinks twice as fast");
        near(lost(hunter(weapon_class::hammer, {ids::recovery_up}), blow(40)), 120 + 20 / 62.5 * (104 + 40), 1e-9, "a quarter more health with the skill");
        near(lost(hunter(weapon_class::hammer, {ids::recovery_down}), blow(40)), 120 + 20 / 37.5 * (104 + 40), 1e-9, "a quarter less health with the other one");
        near(lost(hunter(weapon_class::sword_and_shield), blow(40, 40, 21)), 67 + 5 / 50.0 * 104, 1e-9, "the shield of a sword does not need the hands");
        near(user_data::lost_share(hammer, std::vector{blow(40)}, book, 2) * 9000, 120 + 40 / 50.0 * (104 + 40), 1e-9, "a monster twice as strong");

        // 122 frames to go away and come back, 120 for the fall
        const attack_contact wide(2, 30, false, 102, 184, 1, 40);
        near(user_data::cheapest_answer(attacker(weapon_class::hammer, 200, 0, {}, std::nullopt, {}), wide, book).frames, 120, 0, "the fall is shorter");
        near(user_data::cheapest_answer(hammer, wide, book).frames, 122, 1e-9, "the way out saves the potion");
    }

    void rank_and_rage_hurt_more() {
        user_data::attack_contacts attacks;
        attacks[{false, false, 0}] = {{2, 30, false, 40, std::nullopt, 1, 40}};
        attacks[{true, false, 0}] = {{2, 30, false, 40, std::nullopt, 1, 40}};
        const auto motion = std::make_shared<const user_data::body_motion>(user_data::body_motion({{1, true, lows{0}}}, {}).with_attacks(attacks));
        const user_data::rank_effect rank = user_data::rank_effect(user_data::hunt_rank::g, 1, 1, motion).with_attack(2);
        const user_data::target monster("", {flesh(100, 100)}, std::nullopt, 0, {}, {rank});
        const user_data::target furious = monster.with_statuses({}, user_data::monster_rage(600, 1800, 1, {}, 1.5));
        const move_book book = answer_book();
        const attacker hammer = attacker(weapon_class::hammer, 200, 0, {}, std::nullopt, {}).with_defence(80);
        const auto lost = [&](const user_data::target& against, const fight_phase phase) { return user_data::lost_times(hammer, against, book).of(phase, 0) * 9000; };
        near(lost(furious, fight_phase::calm), 120 + 40 / 50.0 * 144, 1e-9, "the rank makes the blow stronger");
        near(lost(furious, fight_phase::rage), 120 + 60 / 50.0 * 144, 1e-9, "and the rage on top of it");
        near(lost(monster, fight_phase::rage), 120 + 40 / 50.0 * 144, 1e-9, "a monster without a rage of its own");
    }

    void attacks_take_time() {
        // the first part takes twice as much as the other one, but attacks reach the hunter there
        user_data::attack_contacts attacks;
        attacks[{false, false, 0}] = {{2, 30, false, 40, std::nullopt, 45}}; // 45 falls of 120 frames, 0.6 of the time
        attacks[{true, false, 0}] = {{2, 30, false, 40, std::nullopt, 15}};
        attacks[{false, true, 0}] = {{2, 30, false, 40, std::nullopt, 30}};
        const user_data::body_motion motion = user_data::body_motion({{1, true, lows{0, 0}}}, {{0, 100, 200, {{1, true, lows{0, 0}}}}}).with_attacks(attacks);
        const user_data::target monster = moving(2, motion);
        const move_book book = answer_book();
        const attacker hammer(weapon_class::hammer, 200, 0, {}, std::nullopt, {});
        const user_data::lost_time lost = user_data::lost_times(hammer, monster, book);
        near(lost.of(fight_phase::calm, 0), 0.6, 1e-12, "the time the first part costs");
        near(lost.of(fight_phase::rage, 0), 0.2, 1e-12, "it differs in rage");
        check(lost.of(fight_phase::calm, 1) == 0 && lost.of(fight_phase::paralysed, 0) == 0 && lost.of(fight_phase::stunned, 0) == 0 && lost.of(fight_phase::asleep, 0) == 0, "nothing else costs any");
        near(user_data::lost_times(attacker(weapon_class::light_bowgun, 200, 0, {}, std::nullopt, {}), monster, book).of(fight_phase::calm, 0), 0.4, 1e-12, "a shot from far away");
        check(user_data::lost_times(hammer, monster.without_attacks(), book).of(fight_phase::calm, 0) == 0, "without the attacks");

        const user_data::target_choice still(moving(2, user_data::body_motion({{1, true, lows{0, 0}}}, {}).with_attacks(attacks)), {100}, true, lost);
        const user_data::chosen_shares other = still.best(std::vector{2.0, 1.0});
        check(other.get_rate() == 1 && other.get_shares() == std::vector<double>{0, 1} && other.get_lost() == 0, "the other part is quieter");
        const user_data::chosen_shares first = still.best(std::vector{4.0, 1.0});
        near(first.get_rate(), 1.6, 1e-12, "what is left of the time");
        near(first.get_shares().at(0), 0.4, 1e-12, "the share of the attacks");
        near(first.get_lost(), 0.6, 1e-12, "the share of the answers");
        near(still.best(fight_phase::rage, std::vector{2.0, 1.0}, std::vector{2.0, 1.0}).get_rate(), 1.6, 1e-12, "the first one in rage");
        near(still.best(fight_phase::paralysed, std::vector{2.0, 1.0}, std::vector{2.0, 1.0}).get_rate(), 2, 1e-12, "nothing attacks while it is paralysed");

        // 0.4 of the time 1 a frame, down for 200 frames after 100 damage: 250 frames for 100, then 200 for 200
        const user_data::target_choice falls(moving(1, user_data::body_motion({{1, true, lows{0}}}, {{0, 100, 200, {{1, true, lows{0}}}}}).with_attacks(attacks)), {100}, true, lost);
        const user_data::chosen_shares down = falls.best(std::vector{1.0});
        near(down.get_rate(), 300 / 450.0, 1e-12, "nothing attacks while it lies");
        near(down.get_shares().at(0), 300 / 450.0, 1e-12, "the attacks of both");
        near(down.get_lost(), 150 / 450.0, 1e-12, "lost only while it stands");

        // the whole fight says how long the hunter dodged
        const user_data::course_result course = user_data::fight_course(monster, still, std::vector<user_data::option_rates>{{4, 0, 4}, {1, 0, 1}}, {}, {1.1, 3, 30});
        near(course.get_lost(), 0.6, 1e-9, "the lost part of the fight");
        near(course.get_damage(), 0.4 * 4 * 9000, 1e-6, "the damage of the rest");
    }

    using user_data::course_result;
    using user_data::damage_result;
    using user_data::fight_phase;
    using user_data::monster_status;
    using user_data::option_rates;
    using user_data::status_kind;

    constexpr user_data::status_rules rules_of_the_game = {1.1, 3, 30};

    user_data::monster_poison poison_of(const int threshold, const int growth) {
        return user_data::monster_poison(threshold, 150, 10, 20, 1800, 150, growth).with_growths(4);
    }

    // one soft part, in reach for so much of the time while the monster stands and always while it lies
    user_data::target lying_monster(const double in_reach, std::vector<monster_status> statuses, const std::optional<user_data::monster_rage>& rage, const int health = 0, const int growths = 4, const std::optional<user_data::monster_poison>& poison = std::nullopt) {
        const std::vector<user_data::body_stance> flat = {{1, true, lows{0}}};
        const std::vector<user_data::body_stance> usual = {{in_reach, true, lows{0}}, {1 - in_reach, false, lows{0}}};
        const auto motion = std::make_shared<const user_data::body_motion>(usual, std::vector<user_data::part_break>{}, std::map<fight_phase, std::vector<user_data::body_stance>>{{fight_phase::paralysed, flat}, {fight_phase::stunned, flat}, {fight_phase::asleep, flat}});
        const user_data::rank_effect rank = user_data::rank_effect(user_data::hunt_rank::g, 1, 1, motion).with_health(health, 90000, growths);
        return user_data::target("", {flesh(100, 100)}, poison, 0, {}, {rank}).with_statuses(std::move(statuses), rage);
    }

    course_result course_of(const user_data::target& monster, const option_rates& rates, const user_data::strong_hit& strongest = {}, const user_data::status_loads& loads = {}) {
        const user_data::target_choice choice(monster, {100}, true);
        return user_data::fight_course(monster, choice, std::vector{rates}, strongest, rules_of_the_game, loads);
    }

    option_rates dosing(const double raw, const double other, const status_kind kind, const double value, const double gap = 0) {
        option_rates out = {raw, other, raw + other};
        out.doses.at(static_cast<std::size_t>(kind)) = {value, gap};
        return out;
    }

    user_data::monster_rage::factor_list factors_of(const double value) {
        user_data::monster_rage::factor_list out{};
        out.fill(value);
        return out;
    }

    void fights_from_event_to_event() {
        const auto of = [](const status_kind kind, const double raised = 0) { return monster_status(kind, 100, 300, 5, 50, 300, raised); };
        const course_result nothing = course_of(lying_monster(1, {}, std::nullopt), {0.5, 0.25, 0.75});
        check(nothing.get_frames() == 9000 && nothing.get_shares().size() == 1 && nothing.get_monsters() == 0, "five minutes of the same");
        near(nothing.get_damage(), 6750, 1e-6, "the sum of the rates");

        const course_result stunned = course_of(lying_monster(0.5, {of(status_kind::stun)}, std::nullopt), dosing(2, 0, status_kind::stun, 0.2));
        check(stunned.get_count(status_kind::stun) == 4, std::format("stunned {} times", stunned.get_count(status_kind::stun)));
        near(stunned.get_damage(), 10200, 1e-6, "the head is in reach while it lies");

        const course_result paralysed = course_of(lying_monster(1, {of(status_kind::paralysis, 1)}, std::nullopt), dosing(1, 0, status_kind::paralysis, 0.1));
        near(paralysed.get_damage(), 9120, 1e-6, "raw damage counts a tenth more");
        near(course_of(lying_monster(1, {of(status_kind::paralysis, 0.5)}, std::nullopt), dosing(1, 0, status_kind::paralysis, 0.1)).get_damage(), 9060, 1e-6, "only for half of the time");
        near(course_of(lying_monster(1, {of(status_kind::paralysis, 1)}, std::nullopt), dosing(0, 1, status_kind::paralysis, 0.1)).get_damage(), 9000, 1e-6, "an element does not");
        near(course_of(lying_monster(1, {}, std::nullopt), dosing(1, 0, status_kind::paralysis, 0.1)).get_damage(), 9000, 1e-6, "a monster that minds nothing");
        // it falls asleep after 1000 frames with 50 left, which are gone before the wait is over
        const course_result weak = course_of(lying_monster(1, {of(status_kind::sleep)}, std::nullopt, 1050), dosing(1, 0, status_kind::sleep, 0.1), {600, 0, 60});
        const course_result awake = course_of(lying_monster(1, {}, std::nullopt, 1050), {1, 0, 1});
        near(weak.get_damage(), awake.get_damage(), 1e-6, "nobody waits for a monster that is about to die");
        // the poison of the first part never stops, more of it is worth nothing
        const user_data::target sick("", {target_part(50, 50, 50, 0, 0, 0, 0, 0), target_part(50, 50, 50, 0, 0, 0, 0, 0)}, poison_of(200, 0));
        user_data::option_rates poisonous = {0.45, 0, 0.45};
        poisonous.poison = {0.6, 50};
        user_data::option_rates strong = {0.65, 0, 0.65};
        strong.poison = {0.05, 50};
        const user_data::target_choice either(sick, {100}, true);
        const course_result best = user_data::fight_course(sick, either, std::vector{poisonous, strong}, {}, {1.1, 3, 0});
        near(best.get_shares().front().option, 1, 0, "the part that takes more of the attacks");
        // 900 of the 1000 by the end of the fight
        const user_data::target tough = user_data::target("", {flesh(100, 100), flesh(100, 100)}, std::nullopt).with_statuses({{status_kind::paralysis, 1000, 300, 5, 0, 300, 1}}, std::nullopt);
        const course_result in_vain = user_data::fight_course(tough, user_data::target_choice(tough, {100}, true), std::vector{dosing(0.998, 0, status_kind::paralysis, 0.1), option_rates{1, 0, 1}}, {}, rules_of_the_game);
        near(in_vain.get_damage(), 9000, 1e-6, "nobody works for a status that never comes");
        // 5000 frames for the first, the second takes 11000
        const user_data::target wary = user_data::target("", {flesh(100, 100), flesh(100, 100)}, std::nullopt).with_statuses({{status_kind::paralysis, 500, 300, 0, 600, 300, 1}}, std::nullopt);
        const course_result a_single_one = user_data::fight_course(wary, user_data::target_choice(wary, {100}, true), std::vector{dosing(0.998, 0, status_kind::paralysis, 0.1), option_rates{1, 0, 1}}, {}, rules_of_the_game);
        near(a_single_one.get_damage(), 5000 * 0.998 + 300 * 1.1 + 3700, 1e-6, "nor for one more than there will be");
        double frames = 0;
        for (const user_data::course_share& one : paralysed.get_shares()) {
            frames += one.frames;
            check(one.raised == (one.phase == fight_phase::paralysed ? 1.1 : 1) && one.taken == 1 && !one.enraged, "what counts in a phase");
        }
        near(frames, 9000, 1e-6, "all the time is spent");

        user_data::monster_rage::factor_list factors{};
        factors.fill(1);
        const user_data::monster_rage rage(600, 1800, 0.5, factors);
        const course_result angry = course_of(lying_monster(1, {}, rage), {1, 0, 1});
        near(angry.get_damage(), 5700, 1e-6, "half of it while it is angry");
        near(angry.get_enraged(), 6600.0 / 9000, 1e-9, "how long it is angry");
        const course_result dying = course_of(lying_monster(1, {}, rage, 1200), {1, 0, 1});
        near(dying.get_damage(), 6000, 1e-6, "a new monster is calm");
        near(dying.get_monsters(), 5, 1e-6, "five of them");
        // it dies in the middle of a rage that would never end
        const user_data::monster_rage furious(600, 100000, 0.5, factors);
        near(course_of(lying_monster(1, {}, furious, 1200), {1, 0, 1}).get_monsters(), 5, 1e-6, "the next one is not angry yet");
        const auto still = std::make_shared<const user_data::body_motion>(std::vector<user_data::body_stance>{{1, true, lows{0}}}, std::vector<user_data::part_break>{});
        const user_data::target hard("", {flesh(100, 100)}, std::nullopt, 0, {}, {user_data::rank_effect(user_data::hunt_rank::g, 0.5, 1, still).with_health(0, 90000, 4)});
        near(course_of(hard, {1, 0, 1}).get_damage(), 4500, 1e-6, "the rank takes its part");
        // paralysed from 1000 to 1300, the anger is there at 1100
        const course_result patient = course_of(lying_monster(1, {of(status_kind::paralysis)}, user_data::monster_rage(1100, 100000, 1, factors)), dosing(1, 0, status_kind::paralysis, 0.1));
        near(patient.get_enraged(), 7700.0 / 9000, 1e-9, "it gets up before it is angry");
        // the reaction of the part takes a tenth of the time of the attacks, half of that in the rage
        const std::vector<user_data::body_stance> away = {{1, false, lows{std::nullopt}}};
        const auto breaking = std::make_shared<const user_data::body_motion>(std::vector<user_data::body_stance>{{1, true, lows{0}}}, std::vector<user_data::part_break>{user_data::part_break(0, 1000, 100, away)}, std::map<fight_phase, std::vector<user_data::body_stance>>{});
        const user_data::target flinching = user_data::target("", {flesh(100, 100)}, std::nullopt, 0, {}, {user_data::rank_effect(user_data::hunt_rank::g, 1, 1, breaking).with_health(0, 90000, 4)}).with_statuses({}, user_data::monster_rage(1, 100000, 0.5, factors));
        near(course_of(flinching, {1, 0, 1}).get_damage(), 1 + (9000 - 1.1) * 0.5 / 1.05, 1e-6, "the parts lose less in the rage as well");
        factors.fill(1);
        factors.at(0) = 0;
        factors.at(1) = 2;
        near(course_of(lying_monster(1, {}, user_data::monster_rage(600, 100000, 0.5, factors), 9000), {1, 0, 1}).get_frames(), 300 + 2 * 8700, 2, "twice as fast after the first hit");
        factors.at(1) = 0;
        near(course_of(lying_monster(1, {}, user_data::monster_rage(600, 100000, 0.5, factors), 9000), {1, 0, 1}).get_frames(), 1500 + 2 * 7500, 2, "nothing counts above nine tenths of its health");

        const option_rates sleepy = dosing(1, 0, status_kind::sleep, 0.1);
        const course_result asleep = course_of(lying_monster(1, {of(status_kind::sleep)}, std::nullopt), sleepy, {100, 0, 60});
        check(asleep.get_count(status_kind::sleep) == 4, std::format("asleep {} times", asleep.get_count(status_kind::sleep)));
        near(asleep.get_damage(), 9840, 1e-6, "the strongest hit counts three times");
        near(asleep.get_sleep_hits(), 1200, 1e-6, "four of them");
        near(course_of(lying_monster(1, {of(status_kind::sleep)}, std::nullopt), sleepy, {20, 0, 60}).get_damage(), 9000, 1e-6, "a weak hit is not worth the wait");
        near(course_of(lying_monster(1, {of(status_kind::sleep)}, std::nullopt), sleepy, {0, 300, 60}).get_sleep_hits(), 1200, 1e-6, "an element counts once");

        // thresholds of 100, 101 and so on, no time passes for a status that lasts none
        const auto times = [&](const int growths) {
            const monster_status growing(status_kind::stun, 100, 300, 5, 100, 1);
            return course_of(lying_monster(1, {growing}, std::nullopt, 0, growths), dosing(1, 0, status_kind::stun, 1)).get_count(status_kind::stun);
        };
        check(times(4) == 19 && times(6) == 15, std::format("the threshold grows four times, then {} fit, or six times, then {}", times(4), times(6)));

        // a dose of 90 every 900 frames, 15 of it drain before the next one
        user_data::status_counter counter(100, 300, 5, 50, 4);
        near(counter.kept_of({0.1, 900}), 75.0 / 900, 1e-12, "what drains between two doses");
        near(counter.kept_of({0.1, 299}), 0.1, 1e-12, "a dose holds the drain back");
        check(user_data::status_counter().kept_of({1, 0}) == 0, "nothing builds up in an immune monster");
        counter.give(60);
        counter.give_below(60);
        near(counter.get_left(), 1, 1e-12, "one point is missing until the status ends");

        const course_result dead = course_of(lying_monster(0.5, {of(status_kind::stun)}, std::nullopt, 1300), dosing(2, 0, status_kind::stun, 0.2));
        // 1000 frames for 1000, then 150 of the 300 on the ground
        near(dead.get_monsters(), 9000.0 / 1150, 0.2, "a new monster is stunned as easily as the first one");
        check(dead.get_frames() == 9000, "five minutes at least");
        near(course_of(lying_monster(1, {}, std::nullopt, 20000), {1, 0, 1}).get_frames(), 20000, 1e-6, "to the end of the monster");
        near(course_of(lying_monster(1, {}, std::nullopt, 1'000'000), {1, 0, 1}).get_frames(), 90000, 1e-6, "to the end of the quest");
        near(course_of(lying_monster(1, {}, std::nullopt, 3000), {1, 0, 1}).get_monsters(), 3, 1e-9, "three monsters in five minutes");

        option_rates poisons = {1, 0, 1};
        poisons.poison = {0.2, 0};
        // 1000 frames to 200, 1800 of poison, then 199 are there and 76 are missing, and so on
        const course_result poisoned = course_of(lying_monster(1, {}, std::nullopt, 0, 4, poison_of(200, 75)), poisons);
        near(poisoned.get_poison(), 240 * (3 + (9000.0 - 1000 - 3 * (1800 + 380)) / 1800), 1, "poison starts again soon");
        near(poisoned.get_damage(), 9000 + poisoned.get_poison(), 1e-6, "the poison is in the damage");
        // poisoned after 1000 frames, dead 100 of health later, and the next one is well again
        const double tick = 240.0 / 1800;
        near(course_of(lying_monster(1, {}, std::nullopt, 1100, 4, poison_of(200, 75)), poisons).get_poison(), 8 * 100 * tick / (1 + tick), 1e-6, "eight monsters die of a little poison");

        // shots that do nothing but paralyse, 25 each in 10 frames, 20 to begin with
        const auto loading = [&](const std::optional<status_kind> kind, const double value, const int carried, const double raw = 0) {
            option_rates rates = {raw, 0, raw};
            (kind ? rates.doses.at(static_cast<std::size_t>(*kind)) : rates.poison) = {value / 10, 10};
            return user_data::status_loads{{{kind, 0, 10, 20, {rates}}}, {carried}};
        };
        const auto shot_at = [&](const double in_reach, const user_data::status_loads& loads, const int health = 0) {
            return course_of(lying_monster(in_reach, {of(status_kind::paralysis, 1)}, std::nullopt, health), {1, 0, 1}, {}, loads);
        };
        // half of the time in reach: 8 shots for 100 take 80 frames and 20 of setup, that is 50 less, and 300 frames on the ground do 330 instead of 150
        const course_result once = shot_at(0.5, loading(status_kind::paralysis, 25, 4));
        check(once.get_count(status_kind::paralysis) == 1, std::format("paralysed {} times with four shots", once.get_count(status_kind::paralysis)));
        near(once.get_damage(), 4500 - 50 + 180, 1e-6, "what the shots cost and what they bring");
        check(shot_at(0.5, loading(status_kind::paralysis, 25, 3)).get_damage() == 4500, "too few of them are left alone");
        // the last one is only partly needed: 100 takes 4 of 30 as well
        near(shot_at(0.5, loading(status_kind::paralysis, 30, 4)).get_damage(), 4500 - 50 + 180, 1e-6, "whole shots");
        const course_result twice = shot_at(0.5, loading(status_kind::paralysis, 25, 13));
        check(twice.get_count(status_kind::paralysis) == 2, "the next one takes 6 of the 9 that are left, the third would take 8");
        double fired = 0;
        for (const user_data::course_share& one : twice.get_shares()) {
            fired += one.load ? one.frames / 10 : 0;
        }
        near(fired, 10, 1e-6, "four shots and six");
        // 6 of the 20 shots before the monster is angry, then its attacks take half of the time of the others
        const user_data::target irritable = lying_monster(1, {of(status_kind::paralysis, 1)}, user_data::monster_rage(60, 100000, 1, factors_of(1)));
        const user_data::target_choice attacked(irritable, {100}, true, user_data::lost_time({0}, {0.5}));
        const course_result slower = user_data::fight_course(irritable, attacked, std::vector<option_rates>{{1, 0, 1}}, {}, {1.1, 3, 30}, loading(status_kind::paralysis, 5, 20, 1));
        double needed = 0;
        for (const user_data::course_share& one : slower.get_shares()) {
            needed += one.load ? one.frames / 10 : 0;
        }
        check(slower.get_count(status_kind::paralysis) == 1, std::format("paralysed {} times by an angry monster", slower.get_count(status_kind::paralysis)));
        near(needed, 20, 1e-6, "the same shots in more time");
        check(shot_at(1, loading(status_kind::paralysis, 25, 100)).get_count(status_kind::paralysis) == 0, "30 more are not worth 60 frames");
        check(shot_at(1, loading(status_kind::paralysis, 25, 100, 1)).get_count(status_kind::paralysis) > 0, "unless the shots do something");
        check(shot_at(0.5, loading(status_kind::paralysis, 25, 100), 50).get_count(status_kind::paralysis) == 0, "not when it is about to die");
        check(shot_at(0.5, loading(status_kind::sleep, 25, 100)).get_damage() == 4500, "nor against what does not mind them");
        const course_result by_arrows = course_of(lying_monster(1, {}, std::nullopt, 0, 4, poison_of(200, 75)), {1, 0, 1}, {}, loading(std::nullopt, 50, 20));
        // 4, 6 and 7 of the 20 shots
        near(by_arrows.get_damage(), 9000 - 170 - 60 + 720, 1e-6, "three times poisoned, then three shots are too few");
    }

    void fights_are_mixed() {
        const auto fight = [](const double attack, const std::size_t part, const std::string& move, const int sharpenings, std::vector<std::tuple<std::string, int, double, double>> shots = {}) {
            const auto of = [](const damage_source source, const double amount) {
                user_data::damage_split out;
                out.add(source, amount);
                return out;
            };
            std::vector<user_data::fired_shots> fired;
            for (const auto& [name, charge, count, damage] : shots) {
                fired.emplace_back(name, charge, count, of(damage_source::ammo, damage));
            }
            return damage_result(of(damage_source::attack, attack), {move}, part, sharpenings, false, sharpenings + 1, std::move(fired), sharpenings + 2);
        };
        // five minutes, half of every hit counts
        const auto course = [](const std::vector<double>& shares) {
            std::vector<user_data::course_share> out;
            for (std::size_t option = 0; option < shares.size(); option++) {
                out.push_back({option, fight_phase::calm, false, shares.at(option) * user_data::fight_frames, 1, 0.5});
            }
            return course_result(user_data::fight_frames, out, 0, 0, 0, {}, 0, 0);
        };
        const damage_result nothing = user_data::mixed_fight({}, course({}));
        check(nothing.get_total() == 0 && nothing.get_moves().empty(), "nothing to hit");
        check(user_data::mixed_fight({{0, fight(1000, 1, "a", 1)}}, course({0})).get_total() == 0, "a fight that is never fought");

        // the second part takes 90 in two fights, the first one 80 in a single one
        const damage_result mixed = user_data::mixed_fight({{0, fight(200, 0, "leg", 1)}, {1, fight(200, 1, "head", 2)}, {2, fight(200, 1, "neck", 3)}}, course({0.4, 0.25, 0.2}));
        near(mixed.get_damage().get(damage_source::attack), 85, 1e-9, "the shares and the rank");
        check(mixed.get_part() == 1 && mixed.get_moves() == std::vector<std::string>{"head"} && mixed.get_recitals() == 3, "the part that takes the most and the best fight on it");
        const damage_result blunt = user_data::mixed_fight({{0, fight(200, 0, "leg", 10)}, {1, fight(200, 1, "head", 8)}}, course({0.5, 0.2}));
        near(blunt.get_sharpenings(), 7, 0, "the whetstones of every part, none while the hunter does not attack");
        near(blunt.get_reloads(), 8, 0, "the reloads of every part");

        const damage_result shots = user_data::mixed_fight({{0, fight(300, 0, "", 0, {{"Normal", 0, 60, 120}, {"Pierce", 0, 20, 100}})}, {1, fight(200, 1, "", 0, {{"Pierce", 0, 40, 80}, {"Normal", 1, 8, 4}})}}, course({0.5, 0.25}));
        check(shots.get_shots().size() == 3, "the same shots together, another charge alone");
        const auto near_shots = [&](const std::size_t place, const std::string& name, const double count, const double damage) {
            const user_data::fired_shots& one = shots.get_shots().at(place);
            check(one.get_name() == name && std::abs(one.get_count() - count) < 1e-9 && std::abs(one.get_damage().get_total() - damage) < 1e-9, std::format("{} {} times for {}", one.get_name(), one.get_count(), one.get_damage().get_total()));
        };
        near_shots(0, "Normal", 30, 30);
        near_shots(1, "Pierce", 20, 35);
        near_shots(2, "Normal", 2, 0.5);

        // ten minutes: raw damage counts a tenth more for half of the time, an element does not, and two shots of a load
        user_data::damage_split both;
        both.add(damage_source::attack, 100);
        both.add_other(damage_source::element, 50);
        user_data::damage_split arrow;
        arrow.add(damage_source::arrows, 10);
        const course_result lying(18000, {{0, fight_phase::calm, false, 9000, 1, 1}, {0, fight_phase::paralysed, true, 8980, 1.1, 0.5}, {0, fight_phase::calm, false, 20, 1, 1, 0}}, 0, 70, 30, {1, 0, 0}, 0.5, 2);
        const damage_result whole = user_data::mixed_fight({{0, damage_result(both, {"a"}, 3, 5, false, 2)}}, lying, {{"Coating", 3, 10, {arrow}}});
        const user_data::damage_split& split = whole.get_damage();
        near(split.get(damage_source::attack), 100 + 110 * 0.5 * 8980 / 9000, 1e-9, "raw damage in both halves");
        near(split.get(damage_source::element), 50 + 50 * 0.5 * 8980 / 9000, 1e-9, "the element in both halves");
        near(split.get(damage_source::arrows), 20, 1e-9, "two arrows");
        check(split.get(damage_source::poison) == 70 && split.get(damage_source::sleep) == 30, "the poison and the hits that wake it are whole");
        check(whole.get_sharpenings() == 10 && whole.get_recitals() == 4 && whole.get_frames() == 18000 && whole.get_course()->get_monsters() == 2, "twice as many whetstones in twice the time");
        check(whole.get_per_minute() == static_cast<int>(std::lround(split.get_total() / 10)), "the damage in a minute");
        check(whole.get_shots().size() == 1 && whole.get_shots().front().get_name() == "Coating" && whole.get_shots().front().get_count() == 2, "the shots of the load");
        near(both.raised(3).get_total(), 350, 1e-12, "three times the raw damage");
        const course_result loaded(9000, {{0, fight_phase::paralysed, false, 20, 1.1, 0.5, 0}}, 0, 0, 0, {1, 0, 0}, 0, 0);
        near(user_data::mixed_fight({}, loaded, {{"Coating", 3, 10, {arrow}}}).get_damage().get_total(), 11, 1e-9, "the shots of a load count more on a paralysed monster too");
    }

    // how much of the fight goes to the part, by a blade with the reaches of its class
    double time_on(const user_data::loaded_game& game, const attacker& weapon, const user_data::target& monster, const std::size_t part) {
        const user_data::target_choice choice(monster, game.get_moves().reaches_of(weapon.get_class()), true);
        std::vector<double> rates;
        for (const user_data::aim_option& one : choice.get_options()) {
            rates.push_back(user_data::blade_search(weapon, monster, one.part, game.get_moves(), one.low).found().get_damage().get_total() / user_data::fight_frames);
        }
        const user_data::chosen_shares found = choice.best(rates);
        double out = 0;
        for (std::size_t option = 0; option < rates.size(); option++) {
            out += choice.get_options().at(option).part == part ? found.get_shares().at(option) : 0;
        }
        return out;
    }

    void targets_of_the_game(const user_data::loaded_game& game) {
        using user_data::hunt_rank;
        const move_book& book = game.get_moves();
        const auto weapon = [&](const std::string& name) { return user_data::attacker_with(game.weapon_stats_of(game.get_weapons().find(name)->get_id()), {}, {}); };
        const auto damage = [&](const attacker& one, const user_data::target& monster) { return user_data::five_minutes(one, monster, book).get_damage().get_total(); };

        // the head of Fatalis is the softest, but it is up most of the time
        const attacker sword = weapon("Eternal Destroyer");
        const user_data::target& fatalis = game.monster_named("Fatalis");
        check(user_data::five_minutes(sword, standing(fatalis), book).get_part() == 0, "the head of Fatalis takes the most");
        const double head = time_on(game, sword, fatalis, 0);
        const double legs = time_on(game, sword, fatalis, 3);
        check(head > 0.2 && head < 0.5 && legs > 0.3, std::format("Fatalis: the head {:.2f}, the legs {:.2f}", head, legs));
        check(time_on(game, sword, game.monster_named("Lao-Shan Lung"), 5) > 0.99, "Lao-Shan Lung is always in reach");

        // White Fatalis flies out of range of every bow
        const auto time_in_range = [&](const std::string& name, const std::vector<int>& reaches) {
            const user_data::target_choice choice(game.monster_named(name), reaches, false);
            const std::vector<double> shares = choice.best(std::vector(choice.get_options().size(), 1.0)).get_shares();
            return std::ranges::fold_left(shares, 0.0, std::plus{});
        };
        const std::vector<int> bow = user_data::shot_reaches(weapon("Akantor Chaos Bow"), book);
        check(std::ranges::max(bow) > 1500 && std::ranges::max(bow) < 3500, std::format("a bow reaches {}", std::ranges::max(bow)));
        check(time_in_range("White Fatalis", bow) < 0.95 && time_in_range("White Fatalis", bow) > 0.5, std::format("White Fatalis is in range for {:.2f}", time_in_range("White Fatalis", bow)));
        check(time_in_range("White Fatalis", {500}) <= time_in_range("White Fatalis", bow) && time_in_range("White Fatalis", {500}) > 0.3, "a shorter range is no better");
        near(time_in_range("Tigrex", bow), 1, 1e-9, "Tigrex stays on the ground");
        // the farther shots alone reach a high part, the others are left out
        const attacker gun = weapon("Tigrex Skull+");
        const std::vector<int> gun_reaches = user_data::shot_reaches(gun, book);
        const int below_the_best = [&] {
            // the most damage on the ground comes from the shots that get this high
            int out = std::ranges::max(gun_reaches);
            for (const user_data::fired_shots& one : user_data::five_minutes(gun, {"", {flesh(0, 0, 50)}, std::nullopt}, book).get_shots()) {
                out = std::min(out, user_data::reach_of_ammo(gun, *std::ranges::find(book.get_shots().get_kinds(), one.get_name(), &user_data::ammo::get_name)));
            }
            return out;
        }();
        check(below_the_best < std::ranges::max(gun_reaches), "some shots get higher than the best ones");
        const user_data::target high("", {flesh(0, 0, 50).raised_to(below_the_best)}, std::nullopt);
        const user_data::damage_result up = user_data::five_minutes(gun, high, book);
        check(up.get_total() > 0 && std::ranges::all_of(up.get_shots(), [&](const user_data::fired_shots& one) {
            return user_data::reach_of_ammo(gun, *std::ranges::find(book.get_shots().get_kinds(), one.get_name(), &user_data::ammo::get_name)) > below_the_best;
        }), "only the shots that get so high");

        // a shot does not need the monster near
        const user_data::target far("", {flesh(50, 50, 50)}, std::nullopt, 0, {}, {{hunt_rank::g, 1, 1, std::make_shared<const user_data::body_motion>(std::vector<user_data::body_stance>{{1, false, lows{0}}}, std::vector<user_data::part_break>{})}});
        check(damage(gun, far) > 0 && damage(weapon("Akantor Chaos Bow"), far) > 0 && damage(sword, far) == 0, "only a blade has to be near");
        // between the reaches of two charges only the farther ones are shot
        const attacker archer = weapon("Akantor Chaos Bow");
        const auto [short_shot, long_shot] = std::ranges::minmax(bow);
        check(short_shot < long_shot, "the charges reach differently");
        const user_data::damage_result shot_up = user_data::five_minutes(archer, {"", {flesh(0, 0, 50).raised_to(short_shot)}, std::nullopt}, book);
        check(shot_up.get_total() > 0 && std::ranges::all_of(shot_up.get_shots(), [&](const user_data::fired_shots& one) { return user_data::reach_of_arrows(archer, one.get_charge(), book) > short_shot; }), "only the charges that get so high");

        // one part that takes itself out of reach when it is broken: poison does not break it, the lift changes what hits it
        const auto one_part = [&](const int low, const bool breaks, const bool sick = true) {
            const user_data::target& rathian = game.monster_named("Rathian");
            std::vector<user_data::part_break> fall;
            if (breaks) {
                fall.emplace_back(0, 100, 200, std::vector<user_data::body_stance>{{1, true, lows{std::nullopt}}});
            }
            return user_data::target("", {rathian.get_parts().at(1)}, sick ? rathian.get_poison() : std::nullopt, 0, {}, {user_data::rank_effect(hunt_rank::g, 1, 1, std::make_shared<const user_data::body_motion>(std::vector<user_data::body_stance>{{1, true, lows{low}}}, fall)).with_health(0, 0, 4)});
        };
        for (const std::string& name : {std::string("Graviton Hammer"), std::string("Rouge Flames"), std::string("Hunter's Bow I"), std::string("Shooter's Barrel")}) {
            const attacker one = weapon(name);
            // the shots that poison are others than the ones for the damage
            const bool blade = !is_shooter(one.get_class());
            const auto hits_on = [&](const bool breaks, const bool sick) {
                const user_data::damage_split split = user_data::five_minutes(one, one_part(0, breaks, sick), book).get_damage();
                return split.get_total() - split.get(damage_source::poison);
            };
            const auto broken = [](const double hits) { return hits / (1 + hits / user_data::fight_frames * 200 / 100); };
            const double hits = broken(hits_on(false, false));
            near(hits_on(true, false), hits, hits * 1e-9, "the hits break the part: " + name);
            if (blade) {
                const double poison = user_data::five_minutes(one, one_part(0, false), book).get_damage().get(damage_source::poison);
                check(poison > 0, name + " poisons");
                // the poison may be worth another chain in one of the two, that costs less than half of what a part broken by the poison too would
                const double alone = hits_on(false, true);
                const double by_both = alone / (1 + (alone + poison) / user_data::fight_frames * 200 / 100);
                near(hits_on(true, true), broken(alone), (broken(alone) - by_both) / 2, "the poison does not: " + name);
            }
        }
        const attacker hammer = weapon("Graviton Hammer");
        const auto raised = [&](const int low) { return damage(hammer, only(one_part(0, false).get_parts().front().raised_to(low), one_part(0, false).get_poison())); };
        near(damage(hammer, one_part(300, false)), raised(300), 1e-6, "a part that a stance lifts is as high as one that always is");
        check(raised(300) > 0 && raised(300) < raised(0) * 0.99, std::format("fewer hits get up to 300: {:.1f} of {:.1f}", raised(300), raised(0)));

        // the rank
        const attacker lance = weapon("Ukanlos Calamity");
        const user_data::target& rathian = game.monster_named("Rathian");
        check(damage(lance, rathian.in_rank(hunt_rank::g)) < damage(lance, rathian.in_rank(hunt_rank::high)) && damage(lance, rathian.in_rank(hunt_rank::high)) < damage(lance, rathian.in_rank(hunt_rank::low)), "a higher rank takes less");
        near(damage(lance, game.monster_named("Lao-Shan Lung").in_rank(hunt_rank::low)), damage(lance, game.monster_named("Lao-Shan Lung").in_rank(hunt_rank::g)), 0, "Lao-Shan Lung is the same in every rank");
    }

    void parts_of_bodies(const user_data::loaded_game& game) {
        using enum user_data::body_part;
        using place = std::optional<user_data::body_part>;
        const auto is_one_of = [](const place& part, const std::vector<user_data::body_part>& others) { return part && std::ranges::contains(others, *part); };
        std::map<std::string, std::string> unnamed;
        for (const user_data::target& monster : game.get_monsters()) {
            const std::vector<user_data::body_sphere>& body_of = monster.get_aims().get_body();
            const std::string& name = monster.get_name();
            if (monster.get_parts().size() == 1) {
                check(!monster.get_body_part(0), name + " is one part");
                continue;
            }
            std::set<user_data::body_part> known;
            for (std::size_t part = 0; part < monster.get_parts().size(); part++) {
                const place called = monster.get_body_part(part);
                if (!monster.get_aims().can_hit(part)) {
                    check(!called, std::format("part {} of {} has no body", part, name));
                }
                else if (!called) {
                    unnamed[name] += std::to_string(part);
                }
                else {
                    check(known.insert(*called).second, std::format("{} has part {} twice", name, part));
                }
            }
            // where they have to be on the body, it looks along z
            const auto part_at = [&](const auto& where) { return monster.get_body_part(static_cast<std::size_t>(std::ranges::max_element(body_of, {}, where)->get_part())); };
            const place front = part_at([](const user_data::body_sphere& one) { return std::max(one.get_from()[2], one.get_to()[2]) + one.get_radius(); });
            const place rear = part_at([](const user_data::body_sphere& one) { return one.get_radius() - std::min(one.get_from()[2], one.get_to()[2]); });
            const place lowest = part_at([](const user_data::body_sphere& one) { return one.get_radius() - std::min(one.get_from()[1], one.get_to()[1]); });
            check(is_one_of(front, {head, horn, claws, front_tentacles, front_legs}), name + " has the right part in front");
            // the plates of Basarios go to the end of its tail
            check(!known.contains(tail) || is_one_of(rear, {tail, back_and_tail_fin, blades}) || (name == "Basarios" && rear == back), name + " has the right part behind");
            check(is_one_of(lowest, {legs, front_legs, hind_legs, feet, body, claws, front_tentacles, side_tentacles}), name + " stands on the right part");
        }
        check(unnamed == std::map<std::string, std::string>{{"Ash Lao-Shan Lung", "2"}, {"Lao-Shan Lung", "2"}, {"Shen Gaoren", "6"}, {"Ukanlos", "5"}, {"Yama Tsukami", "0124"}}, "the parts that are no single place");
        check(game.monster_named("Kirin").get_body_part(2) == horn && game.monster_named("Tigrex").get_body_part(3) == back, "seen in the game");
    }

    void close_parts_are_searched(const user_data::loaded_game& game) {
        const attacker weapon = user_data::attacker_with(game.weapon_stats_of(170), {}, {});
        const user_data::target monster = standing(game.monster_named("Lunastra"));
        double most = 0;
        for (std::size_t part = 0; part < monster.get_parts().size(); part++) {
            if (monster.get_aims().can_hit(part)) {
                most = std::max(most, user_data::five_minutes(weapon, only(monster.get_parts().at(part), monster.get_poison()), game.get_moves()).get_damage().get_total());
            }
        }
        near(user_data::five_minutes(weapon, monster, game.get_moves()).get_damage().get_total(), most, most * 0.003, "Hydra Bite finds the best part of Lunastra");
    }

    // the monsters as the game builds them
    void shots_at_monsters(const user_data::loaded_game& game) {
        const move_book& book = game.get_moves();
        const auto arrows = [&](const std::string& monster, const int kind, const int charge) {
            const user_data::target& one = game.monster_named(monster);
            double most = 0;
            for (std::size_t part = 0; part < one.get_parts().size(); part++) {
                most = std::max(most, most_hits(one.get_aims().arrows_at(part, kind, charge, book)));
            }
            return most;
        };
        const user_data::bowgun_stats gun(5, 2, {}, {}, 0.85, 1.18, 1.1, 1.2, 3);
        const auto bullets = [&](const std::string& monster, const std::string& name) {
            const user_data::target& one = game.monster_named(monster);
            const std::vector<user_data::ammo>& kinds = book.get_shots().get_kinds();
            const auto kind = std::ranges::find(kinds, name, &user_data::ammo::get_name);
            double most = 0;
            for (std::size_t part = 0; part < one.get_parts().size(); part++) {
                most = std::max(most, most_hits(one.get_aims().ammo_at(part, *kind, gun)));
            }
            return most;
        };
        constexpr int rapid_4 = 3;
        constexpr int scatter_5 = 9;
        constexpr int pierce_3 = 12;
        near(arrows("Giadrome", rapid_4, 2), 4, 1e-9, "Giadrome takes the whole Rapid");
        check(arrows("Giadrome", pierce_3, 2) <= 2.25, "but not Pierce");
        near(arrows("Lao-Shan Lung", pierce_3, 2), 5, 1e-9, "Lao-Shan Lung takes all of Pierce");
        near(arrows("Lao-Shan Lung", scatter_5, 2), 5, 1e-9, "and of Scatter");
        // One sphere of 126 and a shot of 30 make a way of 312, a shot of speed s hits again after 1.7 s, Dragon S for the fifth time after 2.9 s.
        // Pierce S flies at 117 to 127.5: 1 + the average of (312 - 1.7 s) / s = 1.85. Pellet S Lv3 at 79.75 to 85: the fifth ball reaches it in 0.24 of the shots.
        const std::map<std::string, std::pair<double, double>> small = {
            {"Normal S Lv2", {1, 1}}, {"Normal S Lv3", {1, 2}}, {"Pierce S Lv1", {1.8, 1.9}}, {"Pierce S Lv3", {1.8, 1.9}}, {"Pellet S Lv1", {3, 3}}, {"Pellet S Lv3", {4.15, 4.3}}, {"Crag S Lv1", {1, 1}}, {"Clust S Lv3", {1, 1}},
            {"Flaming S", {1, 1}}, {"Water S", {1.8, 1.9}}, {"Dragon S", {5, 5}}, {"Poison S Lv1", {1, 1}}};
        for (const auto& [name, between] : small) {
            const double found = bullets("Giadrome", name);
            check(found >= between.first - 1e-9 && found <= between.second + 1e-9, std::format("{} hits Giadrome {} times", name, found));
        }
        near(bullets("Lao-Shan Lung", "Pierce S Lv3"), 5, 1e-9, "Lao-Shan Lung takes all of Pierce S");
        near(bullets("Rathian", "Dragon S"), 5, 1e-9, "Rathian takes all of Dragon S");
        // Gypceros lets the most through in a part that is not there
        const user_data::target& gypceros = game.monster_named("Gypceros");
        check(!gypceros.get_aims().can_hit(3), "a part without a body");
        for (const auto& [name, stats] : weapons_of(game, {weapon_class::great_sword})) {
            check(user_data::five_minutes(user_data::attacker_with(stats, {}, {}), gypceros, book).get_part() != 3, "no blade hits a part that is not there: " + name);
        }
    }

    constexpr std::size_t monster_groups = 8;

    void ammo_at_every_monster(const user_data::loaded_game& game, const std::size_t group) {
        const user_data::bowgun_stats gun(5, 2, {}, {}, 0.85, 1.18, 1.1, 1.2, 3);
        for (std::size_t place = group; place < game.get_monsters().size(); place += monster_groups) {
            const user_data::target& monster = game.get_monsters().at(place);
            const auto clust = [&](const std::string& name) { return &monster.get_aims().ammo_at(0, *std::ranges::find(game.get_moves().get_shots().get_kinds(), name, &user_data::ammo::get_name), gun); };
            check(clust("Clust S Lv1") == clust("Clust S Lv3") && clust("Clust S Lv1") != clust("Crag S Lv1"), "what flies alike is looked for once");
            for (const user_data::ammo& one : game.get_moves().get_shots().get_kinds()) {
                std::size_t reached = 0;
                for (std::size_t part = 0; part < monster.get_parts().size(); part++) {
                    const std::vector<user_data::shot_aim>& aims = monster.get_aims().ammo_at(part, one, gun);
                    reached += aims.empty() ? 0 : 1;
                    check(most_hits(aims) <= one.get_flight().get_most_hits() + 1e-9, std::format("{} hits {} too often", one.get_name(), monster.get_name()));
                    check(aims.empty() || monster.get_aims().can_hit(part), "nothing hits a part without a body");
                }
                check(reached > 0, std::format("{} hits {}", one.get_name(), monster.get_name()));
            }
        }
    }

    // the most a shot does to a monster with one of its aims, by the distance, the power and the part
    double worth_of_shot(const user_data::target& monster, const std::vector<user_data::flying_piece>& shot) {
        double most = 0;
        for (const std::vector<user_data::shot_aim>& aims : user_data::aims_at(monster.get_aims().get_body(), monster.get_parts(), shot)) {
            for (const user_data::shot_aim& aim : aims) {
                double sum = 0;
                for (const user_data::aimed_hits& hit : aim.get_hits()) {
                    sum += hit.get_count() * hit.get_power() * shot.at(hit.get_arrow()).second * monster.get_parts().at(hit.get_part()).get_shot();
                }
                most = std::max(most, sum);
            }
        }
        return most;
    }

    constexpr std::size_t usual_groups = 4;

    void shots_without_a_monster(const user_data::loaded_game& game, const std::size_t group) {
        const user_data::shot_book& shots = game.get_moves().get_shots();
        const auto strongest = [](const user_data::flight& one) { return one.get_ranges().at(one.best_range()).get_power(); };
        // what a third of the bowguns do to their ammo and the last charge without a skill
        const user_data::bowgun_stats gun(5, 2, {}, {}, 0.95, 1.05, 1.05, 1.2, 2.6);
        constexpr int charge = 2;
        // one shot that hits once, where it does the most
        const user_data::flight single = user_data::ammo_flight(shots.ammo_of(0), gun);
        std::vector<double> softest;
        for (const user_data::target& monster : game.get_monsters()) {
            softest.push_back(worth_of_shot(monster, {{single, 1}}) / strongest(single));
        }
        const auto usual = [&](const std::vector<user_data::flying_piece>& shot) {
            std::vector<double> worths;
            for (std::size_t place = 0; place < softest.size(); place++) {
                worths.push_back(worth_of_shot(game.get_monsters().at(place), shot) / softest.at(place));
            }
            check(worths.size() % 2 == 1, "one monster is in the middle");
            std::ranges::sort(worths);
            return worths.at(worths.size() / 2);
        };
        std::size_t number = 0;
        for (const user_data::ammo& one : shots.get_kinds()) {
            const user_data::flight way = user_data::ammo_flight(one, gun);
            if (way.get_most_hits() == 1) {
                near(user_data::usual_hits_of(one), 1, 0, one.get_name() + " hits once");
            }
            else if (number++ % usual_groups == group) {
                near(user_data::usual_hits_of(one), usual({{way, 1}}) / strongest(way), 0.01, "the usual hits of " + one.get_name());
            }
        }
        for (int kind = 0; kind < 15; kind++) {
            std::vector<user_data::flying_piece> shot;
            double all = 0;
            bool once = true;
            for (const user_data::arrow& one : shots.arrows_of(kind)) {
                const user_data::flight way = user_data::arrow_flight(one, charge, user_data::shell_deviation::usual, game.get_moves());
                shot.emplace_back(way, one.get_power());
                all += one.get_power() * way.get_most_hits() * strongest(way);
                once = once && way.get_most_hits() == 1 && way.get_angle() == 0;
            }
            if (once) {
                near(user_data::usual_share_of_arrows(kind), 1, 0, std::format("all arrows of {} hit one place", kind));
            }
            else if (number++ % usual_groups == group) {
                near(user_data::usual_share_of_arrows(kind), usual(shot) / all, 0.002, std::format("the usual share of {}", kind));
            }
        }
    }

    // with the raw numbers of the game, the skills change nothing but the shots
    attacker shooter(const user_data::weapon_stats& stats, std::set<int> thresholds, const bool silencer = false, const int more_attack = 0) {
        const attacker out(stats.get_class(), stats.get_attack() + more_attack, stats.get_affinity(), stats.get_attributes(), std::nullopt, std::move(thresholds));
        return stats.get_bowgun() ? out.with_gun(*stats.get_bowgun(), silencer) : out.with_bow(stats.get_shots(), stats.get_coatings());
    }

    double shots_of(const user_data::damage_result& result, const std::string_view name) {
        double sum = 0;
        for (const user_data::fired_shots& one : result.get_shots()) {
            sum += one.get_name() == name ? one.get_count() : 0;
        }
        return sum;
    }

    double damage_of_shots(const user_data::damage_result& result) {
        double sum = 0;
        for (const user_data::fired_shots& one : result.get_shots()) {
            sum += one.get_damage().get_total();
        }
        return sum;
    }

    user_data::target two_parts() {
        return {"", {{50, 50, 45, 20, 10, 0, 5, 15}, {20, 20, 15, 5, 5, 5, 5, 5}}, std::nullopt};
    }

    void bows_of_the_game(const user_data::loaded_game& game) {
        const move_book& book = game.get_moves();
        const auto bows = weapons_of(game, {weapon_class::bow});
        check(bows.size() == 117, "every bow of the game");
        int with_power = 0;
        for (const auto& [name, stats] : bows) {
            const auto with = [&](std::set<int> thresholds) { return user_data::five_minutes(shooter(stats, std::move(thresholds)), two_parts(), book); };
            const user_data::damage_result bare = with({});
            near(damage_of_shots(bare), bare.get_damage().get_total(), 1e-6, "the shots add up: " + name);
            check(bare.get_total() > 0 && bare.get_part() == 0, "the soft part: " + name);
            // Scatter 5 without any charge does the most for one of them
            const bool charges = std::ranges::any_of(bare.get_shots(), [](const user_data::fired_shots& one) { return one.get_charge() > 0; });
            check(charges || name == "Dragonhead Harp III", "it is charged: " + name);
            check(charges ? with({ids::focus}).get_total() > bare.get_total() : with({ids::focus}).get_total() >= bare.get_total(), "Focus: " + name);
            check(charges ? with({ids::distracted}).get_total() < bare.get_total() : with({ids::distracted}).get_total() <= bare.get_total(), "Distracted: " + name);
            check(with({ids::runner}).get_total() >= bare.get_total(), "Runner: " + name);
            check(with({ids::flat_footed}).get_total() <= bare.get_total(), "Flat Footed: " + name);
            check(with({ids::capacity_up}).get_total() >= bare.get_total(), "Capacity Up: " + name);
            check(with({ids::auto_reload}).get_total() >= bare.get_total(), "Auto-Reload puts the coating on at once: " + name);
            check(with({ids::every_shot_up}).get_total() >= bare.get_total(), "a skill for the shots: " + name);
            check(shots_of(bare, "Power Coating") <= 50 + 1e-9, "no more than 50 Power Coatings: " + name);
            const double coatings = bare.get_damage().get(damage_source::coatings);
            check(stats.get_coatings().has(user_data::coating_kind::power) ? coatings > 0 : coatings == 0, "Power Coating only for a bow that takes it: " + name);
            with_power += stats.get_coatings().has(user_data::coating_kind::power) ? 1 : 0;
            const user_data::damage_result added = with({198});
            check(stats.get_coatings().has(user_data::coating_kind::power) ? added.get_total() == bare.get_total() : shots_of(added, "Power Coating") > 0 && added.get_total() > bare.get_total(), "Power Coating Add: " + name);
        }
        check(with_power == 105, "the bows with Power Coating");
    }

    // Shell Deviation Down and Up at real monsters, and what of it comes from the database
    void deviation_of_the_game(const user_data::loaded_game& game) {
        std::set<std::pair<int, int>> guns;
        for (const auto& [name, stats] : weapons_of(game, {weapon_class::light_bowgun, weapon_class::heavy_bowgun})) {
            guns.emplace(std::lround(10 * stats.get_bowgun()->get_shot_fall()), std::lround(10 * stats.get_bowgun()->get_shot_sway()));
        }
        check(guns == std::set<std::pair<int, int>>{{12, 26}, {13, 25}, {15, 28}, {12, 30}}, "how far the shots of the bowguns fall and sway");
        const user_data::flight_drift& normal = game.get_moves().get_shots().ammo_of(0).get_flight().get_drift();
        near(normal.get_fall(0), 0.5, 1e-6, "Normal S Lv1 falls");
        near(normal.get_fall(1), 0.75, 1e-6, "by chance farther");
        const user_data::flight_drift& rapid = game.get_moves().get_shots().arrows_of(0).at(0).get_flight().get_drift();
        near(rapid.get_fall(0), 2, 1e-6, "an arrow falls");
        near(rapid.get_fall(1), 1.75, 1e-6, "by chance less far");
        check(!rapid.is_turning(), "an arrow does not turn");
        for (const std::string name : {"Akantor Chaos Bow", "Shooter's Barrel"}) {
            const user_data::weapon_stats& stats = game.weapon_stats_of(game.get_weapons().find(name)->get_id());
            double most_gained = 0;
            double most_lost = 0;
            for (const std::string monster : {"Giadrome", "Rathian", "Kirin"}) {
                // the same monster remembers its aims for all three
                const user_data::target one = standing(game.monster_named(monster));
                const auto damage = [&](const std::set<int>& thresholds) { return user_data::five_minutes(user_data::attacker_with(stats, thresholds, {}), one, game.get_moves()).get_total(); };
                const double usual = damage({});
                const double down = damage({ids::deviation_down});
                const double up = damage({ids::deviation_up});
                check(down >= usual && usual >= up, std::format("{} at {}: {:.0f} with Shell Deviation Up, {:.0f} and {:.0f} with Down", name, monster, up, usual, down));
                most_gained = std::max(most_gained, down / usual - 1);
                most_lost = std::max(most_lost, 1 - up / usual);
            }
            check(most_gained > 0.001 && most_gained < 0.2 && most_lost > 0.01 && most_lost < 0.5, std::format("{} gains {:.4f} and loses {:.4f} with Shell Deviation", name, most_gained, most_lost));
        }
    }

    void bowguns_of_the_game(const user_data::loaded_game& game) {
        const move_book& book = game.get_moves();
        const auto guns = weapons_of(game, {weapon_class::light_bowgun, weapon_class::heavy_bowgun});
        check(guns.size() == 236, "every bowgun of the game");
        int with_crag = 0;
        std::set<int> raising;
        for (const auto& [name, stats] : guns) {
            const auto with = [&](std::set<int> thresholds, const bool silencer = false) { return user_data::five_minutes(shooter(stats, std::move(thresholds), silencer), two_parts(), book); };
            const user_data::damage_result bare = with({});
            near(damage_of_shots(bare), bare.get_damage().get_total(), 1e-6, "the ammo adds up: " + name);
            check(bare.get_total() > 0, "something hits: " + name);
            for (const user_data::loaded_ammo& loaded : stats.get_bowgun()->get_ammo()) {
                const user_data::ammo& one = book.get_shots().ammo_of(loaded.get_ammo_id());
                check(!one.get_carried() || shots_of(bare, one.get_name()) <= *one.get_carried() + 1e-9, std::format("{} of {}", one.get_name(), name));
            }
            // the skill that adds the first of them or all, by the numbers of the ammo
            const std::vector<std::pair<int, std::vector<int>>> adding = {{58, {0, 1, 2}}, {59, {3}}, {60, {3, 4, 5}}, {61, {6}}, {62, {6, 7, 8}}, {63, {9}}, {64, {9, 10, 11}}, {65, {12}}, {66, {12, 13, 14}}};
            for (const auto& [threshold, numbers] : adding) {
                const user_data::damage_result more = with({threshold});
                check(more.get_total() >= bare.get_total() - 1e-6, std::format("{} for {}", threshold, name));
                if (more.get_total() > bare.get_total()) {
                    raising.insert(threshold);
                }
                for (const user_data::loaded_ammo& loaded : stats.get_bowgun()->get_ammo()) {
                    const std::string& ammo = book.get_shots().ammo_of(loaded.get_ammo_id()).get_name();
                    const bool allowed = !loaded.is_from_skill() || std::ranges::contains(numbers, loaded.get_ammo_id());
                    check(shots_of(more, ammo) == 0 || allowed, std::format("{} shoots no {} with {}", name, ammo, threshold));
                    check(shots_of(bare, ammo) == 0 || !loaded.is_from_skill(), std::format("{} shoots no {} by itself", name, ammo));
                }
            }
            const auto best_of = [&](const std::vector<int>& thresholds) {
                double last = bare.get_damage().get_total();
                for (const int threshold : thresholds) {
                    const double now = with({threshold}).get_damage().get_total();
                    check(now >= last - 1e-6, std::format("{} for {}: {} after {}", threshold, name, now, last));
                    last = now;
                }
            };
            best_of({ids::recoil_1, ids::recoil_2});
            best_of({47, 48, 49});
            best_of({ids::gunnery_master, ids::gunnery_king});
            best_of({ids::capacity_up});
            check(with({}, true).get_total() >= bare.get_total(), "a silencer: " + name);
            check(with({52}).get_total() <= bare.get_total(), "Reload Speed -3: " + name);
            with_crag += with({ids::gunnery_king}).get_total() > bare.get_total() ? 1 : 0;
        }
        std::string raised;
        for (const int threshold : raising) {
            raised += std::format(" {}", threshold);
        }
        check(raising == std::set<int>{58, 59, 60, 64, 65, 66}, "the skills whose ammo raises the damage of some bowgun, found" + raised);
        check(with_crag > 0, "Artillery raises the damage of some of them");
    }

    // nothing but one kind of ammo
    attacker gun_with(const user_data::loaded_ammo& loaded, const int attack, std::set<int> thresholds = {}, const int recoil = 0) {
        const weapon_class kind = loaded.get_rapid() ? weapon_class::light_bowgun : weapon_class::heavy_bowgun;
        return attacker(kind, attack, 0, {}, std::nullopt, std::move(thresholds)).with_gun({3, recoil, {}, {loaded}}, false);
    }

    void ammo_of_the_game(const move_book& book) {
        const auto fight = [&](const attacker& weapon, const int part) { return user_data::five_minutes(weapon, {"", {{0, 0, part, 0, 0, 0, 0, 0}}, std::nullopt}, book); };
        constexpr int normal_1 = 0;
        constexpr int normal_2 = 1;
        constexpr int crag_1 = 9;
        constexpr int clust_1 = 12;
        const user_data::loaded_ammo crag(crag_1, 1, std::nullopt);
        const auto blasts = [&](const int attack, const int part, std::set<int> thresholds = {}) { return fight(gun_with(crag, attack, std::move(thresholds)), part).get_damage().get_total(); };
        // the shell hits with 3 percent of the attack, 4 at 100 and at 101 with the critical distance
        near(blasts(100, 1), 9 * (1 + 20), 1e-9, "nine shells of 1 and 20");
        near(blasts(101, 1), blasts(100, 1), 1e-9, "the explosion does not know the attack");
        near(blasts(100, 60), 9 * (2 + 20), 1e-9, "nor the part");
        near(user_data::five_minutes(gun_with(crag, 100), {"", {{0, 0, 1, 50, 0, 0, 0, 0}}, std::nullopt}, book).get_damage().get_total(), 9 * (1 + 20 + 15), 1e-9, "half of its fire of 30");
        near(blasts(100, 1, {ids::gunnery_master}), 9 * (1 + 30), 1e-9, "Artillery Expert");
        near(blasts(100, 1, {ids::gunnery_king}), 9 * (1 + 40), 1e-9, "Artillery God");
        // three shells of three bombs, each hits with 32 and a fire of 2
        const auto bombs = [&](const int fire, std::set<int> thresholds = {}) {
            return user_data::five_minutes(gun_with({clust_1, 1, std::nullopt}, 100, std::move(thresholds)), {"", {{0, 0, 1, fire, 0, 0, 0, 0}}, std::nullopt}, book).get_damage().get_total();
        };
        near(bombs(0), 3 * (1 + 3 * 32), 1e-9, "the bombs of Clust S");
        near(bombs(50), 3 * (1 + 3 * 33), 1e-9, "half of their fire of 2");
        near(bombs(50, {ids::gunnery_king}), bombs(50), 1e-9, "Artillery does not raise the bombs");

        // measured in the game: 28 frames from a weak shot to the next one, 63 more with a fast reload in between and 79 with an ordinary one
        // 24 * 1.5 * 1.15 is 41, a shot of 58 frames and one of six of the reload
        const user_data::loaded_ammo normal(normal_2, 6, std::nullopt);
        near(fight(gun_with(normal, 200), 100).get_damage().get_total(), 99 * 41, 1e-9, "all 99 in the five minutes");
        const user_data::loaded_ammo ricochet(2, 6, std::nullopt);
        near(fight(gun_with(ricochet, 200), 100).get_damage().get_total(), 99 * 34 * 1.57, 1e-6, "20 * 1.5 * 1.15 is 34, a ricochet hits an ordinary monster 1.57 times");
        const user_data::loaded_ammo endless(normal_1, 6, std::nullopt);
        near(fight(gun_with(endless, 200), 100).get_damage().get_total(), 9000 / (28 + 79 / 6.0) * 20, 1e-6, "12 * 1.5 * 1.15 is 20, the recoil of 8 plays the shortest animation");
        near(fight(gun_with(endless, 200, {ids::auto_reload}), 100).get_damage().get_total(), (9000 - 79) / 28.0 * 20, 1e-6, "Auto-Reload loads once");
        const user_data::loaded_ammo rapid(normal_1, 6, user_data::rapid_fire(3, 0.6, 0));
        // 7 * 1.5 is 10, 11 with the bowgun
        near(fight(gun_with(rapid, 200), 100).get_damage().get_total(), 9000 / ((26 + 20 + 46 + 4) / 2.0 + 79 / 6.0) * 3 * 11, 1e-6, "three weaker ones from one of the clip");

        const user_data::loaded_ammo pierce(3, 6, std::nullopt, true);
        check(fight(gun_with(pierce, 200), 100).get_total() == 0 && fight(gun_with(pierce, 200, {61, 58, 65}), 100).get_total() == 0, "ammo the gun does not load");
        near(fight(gun_with(pierce, 200, {59}), 100).get_total(), fight(gun_with({3, 6, std::nullopt}, 200), 100).get_total(), 0, "Pierce S LV1 Add");
        near(fight(gun_with(pierce, 200, {60}), 100).get_total(), fight(gun_with({3, 6, std::nullopt}, 200), 100).get_total(), 0, "Pierce S All LV Add");

        const auto reloads = [&](const user_data::loaded_ammo& one, std::set<int> thresholds = {}) { return fight(gun_with(one, 200, std::move(thresholds)), 100).get_reloads(); };
        check(reloads(normal) == 17, "99 out of a clip of 6");
        check(reloads(normal, {ids::capacity_up}) == 15, "99 out of a clip of 7");
        check(reloads(normal, {ids::auto_reload}) == 1, "Auto-Reload loads once");
        // 9000 / (28 + 79 / 6) are 218.6 shots
        check(reloads(endless) == 37, "the last clip is not emptied");
        const auto fast = [&](const user_data::loaded_ammo& one) { return attacker(weapon_class::heavy_bowgun, 200, 0, {}, std::nullopt, {}).with_gun({7, 0, {}, {one}}, false); };
        near(fight(fast(endless), 100).get_damage().get_total(), 9000 / (28 + 63 / 6.0) * 20, 1e-6, "a fast reload");
    }

    user_data::damage_result result_of(const std::vector<std::pair<damage_source, double>>& amounts, std::vector<user_data::fired_shots> shots = {}, const double minutes = 1) {
        user_data::damage_split split;
        for (const auto& [source, amount] : amounts) {
            split.add(source, amount);
        }
        return {split, {}, 0, 0, false, 0, std::move(shots), 0, minutes * 1800};
    }

    // the numbers are of a minute, what was shot is of the whole fight
    void parts_are_of_a_minute() {
        using user_data::damage_part;
        const user_data::damage_result blade = result_of({{damage_source::attack, 1001}, {damage_source::sharpness, 200}}, {}, 5);
        check(user_data::parts_of(blade) == std::vector<damage_part>{{damage_source::attack, 200}, {damage_source::sharpness, 40}} && blade.get_per_minute() == 240, "a fifth of 5 minutes");
        user_data::damage_split pierce;
        pierce.add(damage_source::ammo, 3000);
        const std::vector<damage_part> parts = user_data::parts_of(result_of({{damage_source::ammo, 3000}}, {{"Pierce S Lv1", 0, 60, pierce}, {"Sleep S Lv1", 0, 8, {}}, {"", 0, 0.2, {}}}, 10));
        check(parts == std::vector<damage_part>{{damage_source::ammo, 300, "Pierce S Lv1", 60}, {damage_source::ammo, 0, "Sleep S Lv1", 8}}, "ammo that does no damage was still shot");
    }

    // a coating is told by its name, also when only the status comes from it
    void parts_name_the_coatings() {
        using user_data::damage_part;
        const auto arrows = [](const double plain, const double more) {
            user_data::damage_split out;
            out.add(damage_source::arrows, plain);
            out.add(damage_source::coatings, more);
            return out;
        };
        const std::vector<damage_part> parts = user_data::parts_of(result_of({{damage_source::arrows, 1000}, {damage_source::coatings, 350}, {damage_source::sleep, 50}},
            {{"Paralysis Coating", 2, 12, arrows(100, 0)}, {"Power Coating", 2, 30, arrows(300, 200)}, {"Power Coating", 1, 20, arrows(200, 100)},
             {"Close Range Coating", 2, 20, arrows(200, 50)}, {"", 2, 40, arrows(200, 0)}}));
        check(parts == std::vector<damage_part>{{damage_source::arrows, 1000}, {damage_source::coatings, 0, "Paralysis Coating", 12}, {damage_source::coatings, 300, "Power Coating", 50},
                                                {damage_source::coatings, 50, "Close Range Coating", 20}, {damage_source::sleep, 50}}, "every coating once");
    }

    void parts_are_whole() {
        using user_data::damage_part;
        check(user_data::parts_of(result_of({{damage_source::attack, 100.4}, {damage_source::sharpness, -20.4}, {damage_source::element, 0.4}, {damage_source::poison, 240}}))
                  == std::vector<damage_part>{{damage_source::attack, 100}, {damage_source::sharpness, -20}, {damage_source::poison, 240}}, "what rounds to nothing is left out");
        check(user_data::parts_of(result_of({{damage_source::attack, 0.4}, {damage_source::element, 0.4}})) == std::vector<damage_part>{{damage_source::element, 1}}, "the sums are rounded");
        user_data::damage_split pierce;
        pierce.add(damage_source::ammo, 300);
        pierce.add(damage_source::critical_hits, 30);
        user_data::damage_split poison;
        poison.add(damage_source::ammo, 40);
        poison.add(damage_source::poison, 240);
        const user_data::damage_result shot = result_of({{damage_source::ammo, 340}, {damage_source::critical_hits, 30}, {damage_source::poison, 240}},
                                                        {{"Poison S Lv1", 0, 8, poison}, {"Pierce S Lv1", 0, 59.6, pierce}});
        check(user_data::parts_of(shot) == std::vector<damage_part>{{damage_source::ammo, 40, "Poison S Lv1", 8}, {damage_source::ammo, 300, "Pierce S Lv1", 60},
                                                                    {damage_source::critical_hits, 30}, {damage_source::poison, 240}}, "every ammo on its own");
    }

    struct poison_dose {
        double at;
        int value;
    };

    std::vector<poison_dose> doses_every(const double frames, const int count, const int value) {
        std::vector<poison_dose> out;
        for (int index = 1; index <= count; index++) {
            out.emplace_back(index * frames, value);
        }
        return out;
    }

    // the two functions of the game, 0x09AC7450 and 0x09ACD860, called for every frame
    double poison_as_the_game(const user_data::monster_poison& poison, const std::vector<poison_dose>& doses) {
        int threshold = poison.get_threshold();
        int built = 0;
        int timer = 0;
        int left = 0;
        int grown = 0;
        bool poisoned = false;
        double damage = 0;
        std::size_t next = 0;
        for (int frame = 0; frame <= 9000; frame++) {
            if (frame > 0 && !poisoned && built != 0 && --timer < 1) {
                timer = poison.get_drain_frames();
                built -= poison.get_drain();
                if (built < 1) {
                    built = 0;
                    timer = 0;
                }
            }
            else if (frame > 0 && poisoned) {
                if (--left < 1) {
                    poisoned = false;
                    timer = 0;
                    if (grown < poison.get_most_growths()) {
                        grown++;
                        threshold += poison.get_growth();
                    }
                }
                else if (--timer < 1) {
                    timer = poison.get_tick_frames();
                    damage += poison.get_tick_damage();
                }
            }
            for (; next < doses.size() && doses.at(next).at <= frame; next++) {
                built += doses.at(next).value;
                if (!poisoned) {
                    timer = poison.get_drain_frames();
                    if (threshold <= built) {
                        built = 0;
                        poisoned = true;
                        left = poison.get_length();
                        timer = 0;
                    }
                }
                else if (threshold <= built) {
                    built = threshold - 1;
                }
            }
        }
        return damage;
    }

    void poison_builds_up() {
        const user_data::monster_poison rathian = poison_of(200, 75);
        near(poison_as_the_game(rathian, doses_every(90, 7, 30)), 240, 0, "the seventh poisons, twelve ticks of 20");
        near(poison_as_the_game(rathian, doses_every(150, 7, 30)), 0, 0, "ten of every dose are gone before the next");
        near(poison_damage(rathian, {}), 0, 0, "no doses");
        near(poison_damage(rathian, {10.0 / 150, 150}), 0, 0, "all of it drains");
        near(poison_damage(poison_of(-1, 0), {1, 50}), 0, 0, "nothing poisons Yian Garuga");
        near(poison_damage(rathian, {200.0 / 7200, 100}), 240, 1e-9, "one poisoning until the end");
        near(poison_damage(rathian, {100, 1}), 5 * 240 - 2 * 240.0 / 1800, 1, "never more than all the time");
        // the end of the five minutes must not make a weaker dose as good as a stronger one
        double before = 0;
        int flat = 0;
        for (int dose = 1; dose <= 200; dose++) {
            const double now = user_data::even_poison(rathian, {dose / 1000.0, 1});
            check(std::abs(now - poison_damage(rathian, {dose / 1000.0, 1})) <= 240, "less than a poisoning off");
            flat += now <= before ? 1 : 0;
            before = now;
        }
        near(flat, 0, 0, "every stronger dose is worth more");
    }

    // in the ranges of the game, when no more than half of a dose drains, hardly ever off by more than two poisonings, on average by nothing
    void poison_frame_by_frame() {
        std::mt19937 random(20261226);
        const auto any = [&](const int from, const int to) { return from + static_cast<int>(random() % static_cast<unsigned>(to - from + 1)); };
        int poisoned = 0;
        double all = 0;
        double all_of_the_game = 0;
        int far = 0;
        for (int round = 0; round < 3000; round++) {
            const int length = any(600, 3600);
            const user_data::monster_poison poison = user_data::monster_poison(any(100, 400), 150, any(10, 15), any(1, 40), length, 150, any(0, 125)).with_growths(any(0, 6));
            const int gap = any(10, 299);
            const int value = gap < 150 ? any(5, 30) : any(30, 45);
            const double expected = poison_as_the_game(poison, doses_every(gap, 9000 / gap, value));
            const double found = poison_damage(poison, {static_cast<double>(value) / gap, static_cast<double>(gap)});
            poisoned += expected > 0 ? 1 : 0;
            all += found / poison.get_tick_damage();
            all_of_the_game += expected / poison.get_tick_damage();
            far += std::abs(found - expected) > 2 * poison.get_rate() * length ? 1 : 0;
        }
        check(poisoned > 1500, "most of them poison");
        near(all / all_of_the_game, 1, 0.03, "as much as in the game");
        check(far <= 3, std::format("{} are off by more than two poisonings", far));
    }

    const user_data::target& monster_of(const user_data::loaded_game& game, const std::string_view name) {
        return *std::ranges::find(game.get_monsters(), name, &user_data::target::get_name);
    }

    // a weapon that does everything at once to every part of every monster
    void courses_of_the_game(const user_data::loaded_game& game) {
        const move_book& book = game.get_moves();
        const user_data::status_rules rules = {book.get("status.raised"), book.get("status.asleep"), book.get("status.sleep_wait")};
        check(rules.asleep == 3 && std::abs(rules.raised - 1.1) < 1e-6 && rules.sleep_wait == 30, "what lying monsters take");
        near(user_data::gain_of({100, 10, 60}, book, 2), 300 + 10 - 120, 1e-12, "the usual attacks are missed while the strongest one is made");
        // every third hit gives a dose, with two attributes every sixth
        const auto dose = [](std::vector<user_data::attribute_value> attributes) {
            const attacker blade(weapon_class::dual_blades, 100, 0, std::move(attributes), std::nullopt, {});
            return user_data::blade_rates(blade, {}, 90, 0, 900).doses.at(static_cast<std::size_t>(status_kind::paralysis));
        };
        const user_data::dose_rate one = dose({{weapon_attribute::paralysis, 30}});
        check(one.value == 1 && one.gap == 30, std::format("a dose of 30 in 30 frames, {} every {}", one.value, one.gap));
        const user_data::dose_rate half = dose({{weapon_attribute::paralysis, 30}, {weapon_attribute::fire, 10}});
        check(half.value == 0.5 && half.gap == 60, std::format("one in 60 frames, {} every {}", half.value, half.gap));
        std::array<int, user_data::status_count> counts{};
        int angry = 0;
        double worst = 1;
        std::string of_worst;
        for (const user_data::target& any : game.get_monsters()) {
            for (const user_data::rank_effect& rank : any.get_ranks()) {
                const user_data::target monster = any.in_rank(rank.get_rank());
                const std::string where = std::format("{} in rank {}", monster.get_name(), static_cast<int>(rank.get_rank()));
                const user_data::target_choice choice(monster, {150, 300, 450}, true);
                double before = 0;
                for (const double power : {0.5, 1.0, 1.1, 2.0, 5.0, 10.0}) {
                    std::vector<option_rates> rates;
                    for (const user_data::aim_option& one : choice.get_options()) {
                        const user_data::target_part& part = monster.get_parts().at(one.part);
                        const double raw = power * part.get_cut() / 30.0;
                        const double other = power * part.get_element(weapon_attribute::fire) / 100.0;
                        rates.push_back({raw, other, raw + other, {user_data::dose_rate{0.15, 100}, user_data::dose_rate{0.1, 200}, user_data::dose_rate{0.1, 400}}, {0.1, 100}});
                    }
                    const course_result found = user_data::fight_course(monster, choice, rates, {power * 100, 0, 60}, rules);
                    check(found.get_frames() >= 9000 - 1e-6 && found.get_frames() <= rank.get_quest_frames() + 1e-6, std::format("{} takes {} frames", where, found.get_frames()));
                    check(found.get_monsters() >= 1 - 1e-6 || found.get_frames() >= rank.get_quest_frames() - 1e-6, where + " ends with a dead monster or a lost quest");
                    double frames = 0;
                    double damage = found.get_poison() + found.get_sleep_hits();
                    for (const user_data::course_share& one : found.get_shares()) {
                        frames += one.frames;
                        damage += one.frames * (rates.at(one.option).raw * one.raised + rates.at(one.option).other) * one.taken;
                    }
                    check(frames <= found.get_frames() + 1e-6, where + " spends more time than there is");
                    // a last hit can do more than there was left
                    check(damage >= found.get_damage() - 1e-6 && damage < found.get_damage() * 1.2 + 1e-6, std::format("{}: the shares do {:.0f} of {:.0f}", where, damage, found.get_damage()));
                    const double rate = found.get_damage() / found.get_frames();
                    if (before > 0 && rate / before < worst) {
                        worst = rate / before;
                        of_worst = std::format("{} with {}", where, power);
                    }
                    before = rate;
                    for (std::size_t kind = 0; kind < counts.size(); kind++) {
                        counts.at(kind) += found.get_count(static_cast<status_kind>(kind));
                        check(found.get_count(static_cast<status_kind>(kind)) == 0 || std::ranges::contains(monster.get_statuses(), static_cast<status_kind>(kind), &monster_status::get_kind), where + " is stopped by something it is immune to");
                    }
                    angry += found.get_enraged() > 0 ? 1 : 0;
                }
            }
        }
        std::cout << std::format("paralysed {}, stunned {}, asleep {} times, angry in {} fights, a stronger weapon does {:.3f} at worst, {}\n", counts.at(0), counts.at(1), counts.at(2), angry, worst, of_worst);
        check(std::ranges::all_of(counts, [](const int one) { return one > 100; }) && angry > 500, "everything happens");
        check(worst > 0.97, "a stronger weapon does no less");
    }

    // of two hits at once the lower one misses, the other one still holds the animation
    void two_hits_at_once(const move_book& book) {
        using user_data::hit_kind;
        const auto frames = [&](const std::optional<int> first, const std::optional<int> second) {
            const std::vector<user_data::weapon_move> moves = {{"idle", "", 0, false, {{hit_kind::blade, 10, 40, 5, 0, 100, true, first}, {hit_kind::blade, 10, 40, 5, 0, 100, true, second}}, {{0, 60, 0, 0, 100}}}};
            const move_book twin({{"sharpness.attack.3", 1}, {"sharpness.element.3", 1}, {"critical.better", 1.25}, {"critical.worse", 0.75}, {"hit.bounce", 0.25}, {"hit.good", 0.45}, {"sharpness.hit", 1}, {"sharpness.bounce", 2}, {"spirit.gain_good", 1}}, {{weapon_class::great_sword, book.factor_of(weapon_class::great_sword)}},
                                 {{weapon_class::great_sword, moves}});
            return user_data::blade_steps(great_sword(), flesh(100).raised_to(200), green, twin).front().get_frames();
        };
        near(frames(300, 300), 40, 0, "both");
        near(frames(100, 300), 40, 0, "the second one");
        near(frames(300, 100), 40, 0, "the first one");
        near(frames(100, 100), 30, 0, "none");
    }

    // every class against a part at any height
    void parts_in_the_air(const user_data::loaded_game& game) {
        const move_book& book = game.get_moves();
        for (int number = 0; number < std::to_underlying(weapon_class::bow); number++) {
            const auto kind = static_cast<weapon_class>(number);
            if (is_shooter(kind)) {
                continue;
            }
            const user_data::weapon_stats weapon = weapons_of(game, {kind}).back().second;
            const auto damage = [&](const int low) { return user_data::five_minutes(user_data::attacker_with(weapon, {}, {}), {"", {flesh(60, 60, 20).raised_to(low)}, std::nullopt}, book).get_damage().get_total(); };
            const int reach = book.reaches_of(kind).back();
            const double ground = damage(0);
            check(reach > 200 && reach < 500 && ground > 0, std::format("class {} reaches {}", number, reach));
            for (int low = 100; low < 500; low += 20) {
                const double high = damage(low);
                // only the last spirit slash gets there, and nothing below fills the gauge for it
                const bool never = low >= reach || (kind == weapon_class::long_sword && low == 400);
                check(never ? high == 0 : high > 0 && high <= ground * 1.0001, std::format("class {} at {}: {} of {}", number, low, high, ground));
            }
        }
    }

    void fights_of_monsters(const user_data::loaded_game& game) {
        using user_data::hunt_rank;
        for (const user_data::target& monster : game.get_monsters()) {
            const std::string& name = monster.get_name();
            check(!monster.get_ranks().empty() && std::ranges::is_sorted(monster.get_ranks(), {}, &user_data::rank_effect::get_rank), "the ranks of " + name);
            for (const user_data::rank_effect& one : monster.get_ranks()) {
                const user_data::body_motion& motion = one.get_motion();
                const auto whole = [](const std::vector<user_data::body_stance>& stances) { return std::abs(std::ranges::fold_left(stances | std::views::transform(&user_data::body_stance::get_share), 0.0, std::plus()) - 1) < 1e-9; };
                check(whole(motion.get_stances()) && std::ranges::all_of(motion.get_breaks(), [&](const user_data::part_break& other) { return whole(other.get_stances()); }), "the time of " + name + " adds up");
                // a health nobody can wear down would never break
                const std::vector<user_data::body_sphere>& body = monster.get_aims().get_body();
                check(std::ranges::all_of(motion.get_breaks(), [&](const user_data::part_break& other) { return std::ranges::any_of(body, [&](const user_data::body_sphere& sphere) { return std::cmp_equal(sphere.get_counted(), other.get_part()); }); }),
                      "the body of " + name + " has every part that breaks");
            }
        }
        const auto of = [&](const std::string& name) { return game.monster_named(name); };
        for (const user_data::target& monster : game.get_monsters()) {
            for (const hunt_rank asked : {hunt_rank::low, hunt_rank::high, hunt_rank::g}) {
                std::set<int> above;
                std::set<int> all;
                for (const user_data::rank_effect& one : monster.get_ranks()) {
                    all.insert(std::to_underlying(one.get_rank()));
                    if (one.get_rank() >= asked) {
                        above.insert(std::to_underlying(one.get_rank()));
                    }
                }
                check(std::to_underlying(monster.in_rank(asked).get_rank().get_rank()) == (above.empty() ? *all.rbegin() : *above.begin()), std::format("{} in rank {}", monster.get_name(), std::to_underlying(asked)));
            }
        }
        const auto near_share = [&](const std::string& name) {
            return std::ranges::fold_left(of(name).get_motion().get_stances(), 0.0, [](const double sum, const user_data::body_stance& one) { return sum + (one.is_near() ? one.get_share() : 0); });
        };
        check(near_share("Plesioth") > 0.2 && near_share("Plesioth") < 0.9, std::format("the hunter is at Plesioth for {:.2f}", near_share("Plesioth")));
        const user_data::target rathian = of("Rathian");
        near(rathian.in_rank(hunt_rank::low).get_rank().get_damage(), 0.95, 0.005, "Rathian in low rank");
        near(rathian.in_rank(hunt_rank::g).get_rank().get_damage(), 0.7, 0.005, "Rathian in G rank");
        near(rathian.in_rank(hunt_rank::g).get_rank().get_part_health(), 3.29, 0.01, "the parts of Rathian in G rank");
        check(rathian.get_rank().get_rank() == hunt_rank::g && of("Lao-Shan Lung").get_rank().get_rank() == hunt_rank::low, "the highest rank when none is chosen");
        check(of("Lao-Shan Lung").in_rank(hunt_rank::g).get_rank().get_rank() == hunt_rank::low && of("White Fatalis").in_rank(hunt_rank::low).get_rank().get_rank() == hunt_rank::high, "the closest rank it is hunted in");
        const auto length = [](const user_data::target& one) { return one.get_motion().get_stances().size(); };
        check(&rathian.in_rank(hunt_rank::low).get_motion() == &rathian.in_rank(hunt_rank::high).get_motion() && length(rathian.in_rank(hunt_rank::g)) != length(rathian.in_rank(hunt_rank::low)), "Rathian fights harder in G rank only");
        const auto falls = std::ranges::find(rathian.get_motion().get_breaks(), 3U, &user_data::part_break::get_part);
        check(falls != rathian.get_motion().get_breaks().end() && falls->get_health() > 0 && falls->get_frames() >= 200 && falls->get_frames() <= 235, "Rathian falls");
        // the only one under the ground
        const auto hidden = [](const user_data::target& one) { return std::ranges::any_of(one.get_motion().get_stances(), [&](const user_data::body_stance& stance) { return !stance.low_of(0) && !stance.low_of(1); }); };
        check(hidden(of("Diablos")) && !hidden(of("Tigrex")), "Diablos digs, Tigrex does not");
        const user_data::target none = user_data::target::none();
        check(none.get_ranks().empty() && none.get_motion().empty() && none.in_rank(hunt_rank::low).get_rank().get_damage() == 1 && none.get_rank().get_part_health() == 1, "no monster has no rank");
    }

    void poison_on_blades(const user_data::loaded_game& game, const weapon_class kind) {
        const move_book& book = game.get_moves();
        const user_data::target rathian = standing(monster_of(game, "Rathian"));
        const user_data::target healthy("", rathian.get_parts(), std::nullopt);
        const auto poison = [&](const attacker& weapon, const user_data::target& against) { return user_data::five_minutes(weapon, against, book).get_damage().get(damage_source::poison); };
        const auto blade = [](const user_data::weapon_stats& stats, std::vector<user_data::attribute_value> attributes) {
            return attacker(stats.get_class(), stats.get_attack(), stats.get_affinity(), std::move(attributes), stats.get_sharpness(), {}, stats.get_shells(), stats.get_notes());
        };
        for (const auto& [name, stats] : weapons_of(game, {kind})) {
            const std::vector<user_data::attribute_value>& attributes = stats.get_attributes();
            if (std::ranges::contains(attributes, weapon_attribute::poison, &user_data::attribute_value::get_kind)) {
                const attacker weapon = blade(stats, attributes);
                const double done = poison(weapon, rathian);
                // 12 of its poison come every 195 frames and 10 of them drain
                check((done >= 240) == (name != "Shell Hammer"), std::format("{} poisons, {}", name, done));
                // a little of the attacks is given up when the poison makes up for it, and a stop chosen with it can wear the blade less in the same time
                const double attacks = user_data::five_minutes(weapon, rathian, book).get_damage().get_total() - done;
                const double most = user_data::five_minutes(weapon, healthy, book).get_damage().get_total();
                constexpr double other_stop = 1.01;
                check(attacks <= most * other_stop && attacks >= most * 0.98, std::format("the attacks hardly change with poison: {}, {:.1f} instead of {:.1f}", name, attacks, most));
                near(poison(weapon, monster_of(game, "Yian Garuga")), 0, 0, "Yian Garuga does not mind " + name);
                near(poison(weapon, user_data::target::none()), 0, 0, "no monster, no poison: " + name);
                // the poison takes the same in every rank, a dose at the end can come a little later
                const user_data::damage_split hard = user_data::five_minutes(weapon, standing(rathian, 0.5), book).get_damage();
                check(hard.get(damage_source::poison) >= done * 0.99 && hard.get_total() >= (attacks / 2 + done) * 0.997 && hard.get_total() - hard.get(damage_source::poison) <= most / 2 * other_stop,
                      std::format("the rank leaves the poison of {} alone: {:.1f} of {:.1f}, else {:.1f} of {:.1f}", name, hard.get(damage_source::poison), hard.get_total(), done, attacks + done));
            }
            else if (stats.get_class() == weapon_class::hammer) {
                near(poison(blade(stats, attributes), rathian), 0, 0, "no poison on " + name);
            }
        }
    }

    void poison_of_shots(const user_data::loaded_game& game, const weapon_class kind) {
        const move_book& book = game.get_moves();
        const user_data::target rathian = standing(monster_of(game, "Rathian"));
        const user_data::target hard_rathian = standing(rathian, 0.5);
        const user_data::target healthy("", rathian.get_parts(), std::nullopt, 0, rathian.get_aims().get_body());
        int coated = 0;
        for (const auto& [name, stats] : weapons_of(game, {kind})) {
            const attacker weapon = shooter(stats, {});
            const user_data::damage_result sick = user_data::five_minutes(weapon, rathian, book);
            check(sick.get_total() >= user_data::five_minutes(weapon, healthy, book).get_total(), "poison only when it pays: " + name);
            near(user_data::five_minutes(weapon, monster_of(game, "Yian Garuga"), book).get_damage().get(damage_source::poison), 0, 0, "Yian Garuga does not mind " + name);
            const double of_poison = sick.get_damage().get(damage_source::poison);
            const double hard = user_data::five_minutes(weapon, hard_rathian, book).get_damage().get_total();
            const double as_before = (sick.get_damage().get_total() - of_poison) / 2 + of_poison;
            check(hard >= as_before * (1 - 1e-9), std::format("the rank leaves the poison alone: {}, {:.1f} instead of {:.1f}", name, hard, as_before));
            const double shot = shots_of(sick, "Poison Coating");
            check(shot == 0 || (stats.get_coatings().has(user_data::coating_kind::poison) && shot <= 20 + 1e-9), "Poison Coatings: " + name);
            check(shots_of(sick, "Poison S Lv1") <= 12 && shots_of(sick, "Poison S Lv2") <= 8, "Poison S: " + name);
            coated += shot > 0 ? 1 : 0;
        }
        check((coated > 0) == (kind == weapon_class::bow), "some bows poison Rathian");
    }

    void statuses_of_blades(const user_data::loaded_game& game) {
        const move_book& book = game.get_moves();
        const user_data::target rathian = game.monster_named("Rathian").in_rank(user_data::hunt_rank::g);
        const user_data::target lao = game.monster_named("Lao-Shan Lung").in_rank(user_data::hunt_rank::g);
        const auto count = [&](const attacker& weapon, const user_data::target& monster, const status_kind kind) { return user_data::five_minutes(weapon, monster, book).get_course()->get_count(kind); };
        const auto minute = [&](const attacker& weapon, const user_data::target& monster) {
            const damage_result found = user_data::five_minutes(weapon, monster, book);
            return found.get_damage().get_total() / found.get_frames();
        };
        const auto without = [](const user_data::target& monster, const status_kind kind) {
            std::vector<monster_status> left = monster.get_statuses();
            std::erase_if(left, [&](const monster_status& one) { return one.get_kind() == kind; });
            return monster.with_statuses(left, monster.get_rage());
        };
        int stunned = 0;
        for (const auto& [name, stats] : weapons_of(game, {weapon_class::hammer, weapon_class::hunting_horn})) {
            const attacker weapon = user_data::attacker_with(stats, {}, {});
            stunned += count(weapon, rathian, status_kind::stun) > 0 ? 1 : 0;
            check(minute(weapon, rathian) >= minute(weapon, without(rathian, status_kind::stun)) * 0.99, "a stun does not harm: " + name);
        }
        check(stunned > 20, std::format("{} weapons stun Rathian", stunned));
        const auto first = [&](const weapon_class kind) { return weapons_of(game, {kind}).front().second; };
        check(count(user_data::attacker_with(first(weapon_class::great_sword), {}, {}), rathian, status_kind::stun) == 0, "a great sword never stuns");

        for (const weapon_class kind : {weapon_class::great_sword, weapon_class::sword_and_shield, weapon_class::dual_blades, weapon_class::long_sword}) {
            const user_data::weapon_stats stats = first(kind);
            const auto with = [&](std::vector<user_data::attribute_value> attributes) {
                return attacker(stats.get_class(), stats.get_attack(), stats.get_affinity(), std::move(attributes), stats.get_sharpness(), {}, stats.get_shells(), stats.get_notes());
            };
            const std::string name = std::format("class {}", static_cast<int>(kind));
            const double bare = minute(with({}), rathian);
            const double paralysing = minute(with({{weapon_attribute::paralysis, 40}}), rathian);
            check(paralysing > bare && minute(with({{weapon_attribute::paralysis, 45}}), rathian) >= paralysing * 0.99, std::format("paralysis: {}, {:.3f} instead of {:.3f}", name, paralysing, bare));
            check(count(with({{weapon_attribute::paralysis, 40}}), rathian, status_kind::paralysis) > 0, "Rathian is paralysed: " + name);
            check(minute(with({{weapon_attribute::sleep, 40}}), rathian) >= bare * (1 - 1e-9), "sleep only when it pays: " + name);
            near(minute(with({{weapon_attribute::paralysis, 40}}), lao), minute(with({}), lao), 1e-9, "Lao-Shan Lung minds nothing: " + name);
            near(minute(with({{weapon_attribute::paralysis, 40}}), user_data::target::none()), minute(with({}), user_data::target::none()), 1e-9, "no monster, no status: " + name);
        }
        const user_data::weapon_stats great = first(weapon_class::great_sword);
        const attacker sleepy(great.get_class(), great.get_attack(), great.get_affinity(), {{weapon_attribute::sleep, 40}}, great.get_sharpness(), {});
        const damage_result woken = user_data::five_minutes(sleepy, rathian, book);
        check(woken.get_course()->get_count(status_kind::sleep) > 0 && woken.get_damage().get(damage_source::sleep) > 0, "a great sword wakes Rathian with a strong hit");
    }

    void statuses_of_shots(const user_data::loaded_game& game) {
        const move_book& book = game.get_moves();
        const user_data::target rathian = game.monster_named("Rathian").in_rank(user_data::hunt_rank::g);
        const user_data::target lao = game.monster_named("Lao-Shan Lung").in_rank(user_data::hunt_rank::g);
        const user_data::target tigrex = game.monster_named("Tigrex").in_rank(user_data::hunt_rank::g);
        const user_data::target rajang = game.monster_named("Rajang").in_rank(user_data::hunt_rank::g);
        const auto minute = [](const damage_result& one) { return one.get_damage().get_total() / one.get_frames(); };
        const auto without = [](const user_data::target& monster) { return monster.with_statuses({}, monster.get_rage()); };
        std::map<std::string, int> used;
        for (const auto& [name, stats] : weapons_of(game, {weapon_class::bow, weapon_class::light_bowgun, weapon_class::heavy_bowgun})) {
            const attacker weapon = shooter(stats, {});
            for (const user_data::target* monster : {&rathian, &tigrex, &rajang, &lao}) {
                const damage_result found = user_data::five_minutes(weapon, *monster, book);
                const double bare = minute(user_data::five_minutes(weapon, without(*monster), book));
                check(minute(found) >= bare * 0.99, std::format("{} on {}: {:.3f} with the statuses, {:.3f} without", name, monster->get_name(), minute(found), bare));
                for (const auto& [shot, most] : {std::pair("Paralysis Coating", 20), std::pair("Sleep Coating", 20), std::pair("Poison Coating", 20), std::pair("Para S Lv1", 12), std::pair("Para S Lv2", 8), std::pair("Sleep S Lv1", 12), std::pair("Sleep S Lv2", 8), std::pair("Poison S Lv1", 12), std::pair("Poison S Lv2", 8), std::pair("Crag S Lv1", 9), std::pair("Crag S Lv2", 9), std::pair("Crag S Lv3", 9)}) {
                    const double count = shots_of(found, shot);
                    check(count <= most * 1.001, std::format("{} fires {} {:.2f} times", name, shot, count));
                    used[shot] += count > 0 ? 1 : 0;
                    check(monster != &lao || count == 0 || std::string_view(shot).starts_with("Para S") || std::string_view(shot).starts_with("Poison") || std::string_view(shot).starts_with("Crag"), std::format("nothing stops Lao-Shan Lung: {}, {}", name, shot));
                }
            }
        }
        for (const auto& [shot, count] : used) {
            std::cout << std::format("{} on {} weapons\n", shot, count);
        }
        check(used["Poison Coating"] > 0 && used["Sleep S Lv2"] > 0, "some of them are worth it");
        const auto done_by = [&](const std::string& name, const user_data::target& monster) { return user_data::five_minutes(shooter(game.weapon_stats_of(game.get_weapons().find(name)->get_id()), {}), monster, book); };
        const auto carries_all = [&](const std::string& name, const user_data::target& monster) {
            const damage_result found = done_by(name, monster);
            for (const user_data::loaded_ammo& loaded : game.weapon_stats_of(game.get_weapons().find(name)->get_id()).get_bowgun()->get_ammo()) {
                const user_data::ammo& one = book.get_shots().ammo_of(loaded.get_ammo_id());
                check(!one.get_carried() || shots_of(found, one.get_name()) <= *one.get_carried() * 1.001, std::format("{} {:.2f} times on {} in {:.0f} frames", one.get_name(), shots_of(found, one.get_name()), monster.get_name(), found.get_frames()));
            }
        };
        carries_all("Lao-Shan Lung Cannon", game.monster_named("Yama Tsukami")); // a long fight with little ammo
        carries_all("Grenade Launcher", game.monster_named("Khezu").in_rank(user_data::hunt_rank::g)); // the same ammo stuns and hurts
        // the stronger charge poisons Rajang twice, the one that looks better at first only once
        const damage_result twice = done_by("Daimyo's Warbow II", rajang);
        check(twice.get_damage().get(damage_source::poison) > 400, std::format("the poison does {:.0f}", twice.get_damage().get(damage_source::poison)));

        // seldom in reach unless something stops it
        const std::vector<user_data::body_stance> gone = {{0.2, true, lows{0}}, {0.8, false, lows{std::nullopt}}};
        const std::vector<user_data::body_stance> there = {{1, true, lows{0}}};
        const auto motion = std::make_shared<const user_data::body_motion>(gone, std::vector<user_data::part_break>{}, std::map<fight_phase, std::vector<user_data::body_stance>>{{fight_phase::paralysed, there}, {fight_phase::stunned, there}, {fight_phase::asleep, there}});
        const user_data::target flying = user_data::target("", {target_part(50, 50, 50, 20, 20, 20, 20, 20).with_stun(100)}, std::nullopt, 0, {}, {user_data::rank_effect(user_data::hunt_rank::g, 1, 1, motion).with_health(0, 0, 4)})
                                             .with_statuses({{status_kind::paralysis, 50, 300, 5, 0, 300, 1}, {status_kind::stun, 60, 300, 5, 50, 300, 0}}, std::nullopt);
        const std::set<int> all_coatings = {ids::paralysis_coating, ids::sleep_coating};
        int paralysed = 0;
        int stunned = 0;
        for (const auto& [name, stats] : weapons_of(game, {weapon_class::bow, weapon_class::light_bowgun, weapon_class::heavy_bowgun})) {
            const damage_result found = user_data::five_minutes(shooter(stats, all_coatings), flying, book);
            const double coated = shots_of(found, "Paralysis Coating");
            check(stats.get_class() != weapon_class::bow || (coated > 0 && coated <= 20 * 1.01 && found.get_course()->get_count(status_kind::paralysis) > 0), std::format("{} paralyses with {:.1f} arrows", name, coated));
            check(shots_of(found, "Sleep Coating") == 0 && shots_of(found, "Sleep S Lv1") == 0, "it does not sleep: " + name);
            paralysed += shots_of(found, "Para S Lv1") + shots_of(found, "Para S Lv2") > 0 ? 1 : 0;
            stunned += found.get_course()->get_count(status_kind::stun) > 0 ? 1 : 0;
        }
        check(paralysed > 50 && stunned > 10, std::format("{} bowguns paralyse, {} stun", paralysed, stunned));

        // of one arrow of Rapid 1 with the third charge
        const auto dose = [&](const bool improved, const std::set<int>& thresholds) {
            const user_data::weapon_stats& any = weapons_of(game, {weapon_class::bow}).front().second;
            const attacker bow = attacker(weapon_class::bow, any.get_attack(), 0, {}, std::nullopt, thresholds)
                                     .with_bow({{0, false}, {0, false}, {0, false}}, user_data::bow_coatings({{user_data::coating_kind::paralysis, improved}}));
            const std::vector<user_data::aim_option> options = {{0, 0}};
            const user_data::shooter shots = user_data::bow_shots(bow, flying, options, book);
            check(shots.stock.loads.size() == 3 && shots.stock.supplies == std::vector{20}, "a load for every charge from the same coatings");
            const user_data::status_load& one = shots.stock.loads.at(2);
            return one.rates.front().doses.at(0).value * one.frames;
        };
        const double arrows = std::round(dose(false, {}) / 16);
        near(dose(false, {}), 16 * arrows, 1e-6, "13 times 1.3");
        near(dose(true, {}), 25 * arrows, 1e-6, "with the better coating");
        near(dose(true, {ids::status_up}), 28 * arrows, 1e-6, "with the skill");

        // what a bow without coatings builds up with a skill
        const user_data::target minds_all = flying.with_statuses({{status_kind::paralysis, 50, 300, 5, 0, 300, 1}, {status_kind::sleep, 50, 300, 5, 0, 300, 0}}, std::nullopt);
        const auto added = [&](const std::set<int>& thresholds) {
            const attacker bow = attacker(weapon_class::bow, 200, 0, {}, std::nullopt, thresholds).with_bow({{0, false}}, user_data::bow_coatings());
            std::vector<std::optional<status_kind>> out;
            for (const user_data::status_load& one : user_data::bow_shots(bow, minds_all, std::vector<user_data::aim_option>{{0, 0}}, book).stock.loads) {
                out.push_back(one.kind);
            }
            return out;
        };
        using kinds = std::vector<std::optional<status_kind>>;
        check(added({}).empty() && added({ids::close_coating}).empty(), "no status without its coating");
        check(added({ids::paralysis_coating}) == kinds{status_kind::paralysis}, "Paralysis Coating Add");
        check(added({ids::sleep_coating}) == kinds{status_kind::sleep}, "Sleep Coating Add");
    }

    void close_range_coating(const user_data::loaded_game& game) {
        const move_book& book = game.get_moves();
        const user_data::target rathian = game.monster_named("Rathian").in_rank(user_data::hunt_rank::g);
        int better = 0;
        int added = 0;
        for (const auto& [name, stats] : weapons_of(game, {weapon_class::bow})) {
            const attacker weapon = shooter(stats, {});
            const damage_result usual = user_data::five_minutes(weapon, rathian, book);
            const damage_result near_it = user_data::five_minutes(weapon.with_close_coating(true), rathian, book);
            check(shots_of(usual, "Close Range Coating") == 0, "only when the hunter wants it: " + name);
            const double shot = shots_of(near_it, "Close Range Coating");
            // the length of the fight is only known to a part in a hundred
            check(shot <= 20 * 1.01 && (stats.get_coatings().has(user_data::coating_kind::close_range) || shot == 0), std::format("only a bow that takes it: {}, {:.2f} times", name, shot));
            check(near_it.get_damage().get_total() / near_it.get_frames() >= usual.get_damage().get_total() / usual.get_frames() * 0.999, "it does no harm: " + name);
            better += shot > 0 ? 1 : 0;
            if (!stats.get_coatings().has(user_data::coating_kind::close_range)) {
                const auto with = [&](const std::set<int>& thresholds) { return shots_of(user_data::five_minutes(shooter(stats, thresholds).with_close_coating(true), rathian, book), "Close Range Coating"); };
                added += with({ids::close_coating}) > 0 ? 1 : 0;
                check(with({ids::paralysis_coating, ids::sleep_coating}) == 0, "another coating is not enough: " + name);
            }
        }
        check(better > 0, std::format("{} bows use it", better));
        check(added > 0, std::format("{} bows use it with Close Range Coating Add", added));
        int alone = 0;
        for (const auto& [name, stats] : weapons_of(game, {weapon_class::bow})) {
            const user_data::weapon_damage found = user_data::damage_with_skills(stats, {}, {}, user_data::target::none(), book, true);
            alone += shots_of(found.get_plain(), "Close Range Coating") + shots_of(found.get_with_skills(), "Close Range Coating") > 0 ? 1 : 0;
        }
        check(alone == 0, std::format("{} bows are near no monster", alone));
        const user_data::flight way(user_data::flight_kind::goes_through, 3, 10, 1, 0, {{5, 1}, {10, 1.5}, {20, 0.8}}, {30});
        const user_data::flight strong = way.strong_from_near();
        check(strong.get_ranges().at(0).get_power() == 1.5 && strong.get_ranges().at(1).get_power() == 1.5 && strong.get_ranges().at(2).get_power() == 0.8, "only the nearest range changes");
        // measured in the game: 150 of Pierce S Lv3 from a gun of 0.75 and 1.5 flies with 97.6 to 112.5
        const user_data::flight pierce(user_data::flight_kind::goes_through, 5, 150, 0.7, 0, {{7, 1}}, {30}, -10);
        near(pierce.changed(0.75, 0, 1, 1.5).get_speed(), 105, 1e-9, "the speed in the middle of what chance makes of it");
        near(pierce.changed(1, -21, 1, 1).get_speed(), 124, 1e-9, "an arrow gets slower with less charge");
    }

    void amounts_of_poison(const user_data::loaded_game& game) {
        const auto poison = [&](const attacker& weapon, const user_data::target& against) { return user_data::five_minutes(weapon, against, game.get_moves()).get_damage().get(damage_source::poison); };
        const auto blades = std::ranges::count_if(game.get_weapons().get_weapons(), [&](const data_structures::weapon& weapon) {
            return !is_shooter(weapon.get_class())
                && std::ranges::contains(game.weapon_stats_of(weapon.get_id()).get_attributes(), weapon_attribute::poison, &user_data::attribute_value::get_kind);
        });
        check(blades == 93, std::format("the blades with poison, {}", blades));

        // four shots poison, four more are kept for the end, three of the new threshold of 150 are missing then
        const user_data::target weak = only({0, 0, 50, 0, 0, 0, 0, 0}, poison_of(100, 50));
        constexpr int poison_1 = 22;
        near(poison(gun_with({poison_1, 3, std::nullopt}, 200), weak), 480, 0, "the ammo waits for the end of the poison");
        near(poison(gun_with({poison_1, 3, std::nullopt}, 200, {ids::status_up}), weak), 480, 0, "28 of each");

        // Rapid Lv1 without a charge: 13 * 0.5 is 6, 7 with Status Attack Up, 9 from a bow that raises it, 20 arrows
        const auto poisons = [&](const int threshold, const bool improved, std::set<int> thresholds) {
            const attacker bow = attacker(weapon_class::bow, 200, 0, {}, std::nullopt, std::move(thresholds)).with_bow({user_data::bow_shot(0, false)}, user_data::bow_coatings({{user_data::coating_kind::poison, improved}}));
            return poison(bow, {"", {{0, 0, 50, 0, 0, 0, 0, 0}}, poison_of(threshold, 500)}) > 0;
        };
        check(poisons(120, false, {}) && !poisons(121, false, {}), "6 of each arrow");
        check(poisons(140, false, {ids::status_up}) && !poisons(141, false, {ids::status_up}), "7 of each arrow with Status Attack Up");
        const auto added = [&](std::set<int> thresholds) {
            const attacker bow = attacker(weapon_class::bow, 200, 0, {}, std::nullopt, std::move(thresholds)).with_bow({user_data::bow_shot(0, false)}, user_data::bow_coatings());
            return poison(bow, {"", {{0, 0, 50, 0, 0, 0, 0, 0}}, poison_of(120, 500)}) > 0;
        };
        check(!added({}) && !added({196, 197, 198, 199}) && added({195}), "Poison Coating Add");
        check(poisons(180, true, {}) && !poisons(181, true, {}), "9 of each arrow");

        // the chain is looked for with its poison: a little more damage must not cost half of the poison
        const user_data::target gravios = game.monster_named("Black Gravios").in_rank(user_data::hunt_rank::g);
        const user_data::weapon_stats& lance = game.weapon_stats_of(game.get_weapons().find("Grand Slam")->get_id());
        const auto done = [&](const std::set<int>& thresholds) { return in_five_minutes(user_data::five_minutes(user_data::attacker_with(lance, thresholds, {}).with_defence(500), gravios, game.get_moves())); };
        const double plain = done({});
        for (const int skill : {ids::evade_1, ids::evade_2, ids::art_of_unsheathing}) {
            const double helped = done({skill});
            check(helped >= 0.99 * plain, std::format("{} on the poison of Grand Slam: {:.0f} instead of {:.0f}", skill, helped, plain));
        }

        // chosen with the poison the chains hit more often and do less without it, and it is in none of them
        int others = 0;
        for (const data_structures::weapon& one : game.get_weapons().get_weapons()) {
            const user_data::weapon_stats& stats = game.weapon_stats_of(one.get_id());
            if (is_shooter(one.get_class()) || !std::ranges::contains(stats.get_attributes(), weapon_attribute::poison, &attribute_value::get_kind)) {
                continue;
            }
            const attacker weapon = user_data::attacker_with(stats, {}, {});
            user_data::blade_plans plans(weapon, gravios.get_parts().front(), game.get_moves());
            user_data::blade_plans poisonous(weapon, gravios.get_parts().front(), game.get_moves(), 5);
            const user_data::chain& cycle = plans.plan_of(plans.get_top(), {}, 0).get_cycle();
            const user_data::chain& other = poisonous.plan_of(plans.get_top(), {}, 0).get_cycle();
            const auto hits = [](const user_data::chain& chain) { return chain.get_hits() / chain.get_frames(); };
            others += hits(other) > hits(cycle) ? 1 : 0;
            check(hits(other) >= hits(cycle) - 1e-9 && other.get_rate() <= cycle.get_rate() + 1e-9 && other.get_rate() + 5 * hits(other) >= cycle.get_rate() + 5 * hits(cycle) - 1e-9, "the chain with the poison of " + one.get_name());
            check(other.get_damage().get(damage_source::poison) == 0 && poisonous.stop_of(plans.get_top(), plans.get_top(), {}).get_after().get_damage().get(damage_source::poison) == 0, "no poison in the chain of " + one.get_name());
        }
        check(others > 10, std::format("{} blades have another chain for the poison", others));

        // it dies every 74 seconds and the threshold begins again, so the poison is worth more than in five minutes at one monster
        const user_data::target weak_one = game.monster_named("Azure Rathalos").in_rank(user_data::hunt_rank::low);
        const user_data::weapon_stats& sword = game.weapon_stats_of(game.get_weapons().find("Wyvern Blade \"Verde\"")->get_id());
        const auto slain = [&](const std::set<int>& thresholds) { return in_five_minutes(user_data::five_minutes(user_data::attacker_with(sword, thresholds, {}).with_defence(500), weak_one, game.get_moves())); };
        check(slain({ids::fast_sharpening}) >= 0.99 * slain({}), std::format("a quick whetstone costs no poison: {:.0f} instead of {:.0f}", slain({ids::fast_sharpening}), slain({})));
    }

    // white is hardly better than blue on this part, but blue is much better than yellow
    void blunt_blades_are_sharpened(const user_data::loaded_game& game) {
        for (const char* name : {"World's End", "Great Kris"}) {
            const user_data::attacker weapon = user_data::attacker_with(game.weapon_stats_of(game.get_weapons().find(name).value().get_id()), {}, {});
            check(user_data::five_minutes(weapon, game.monster_named("Rathian"), game.get_moves()).get_sharpenings() > 0, "a blade that gets blunt is sharpened: " + std::string(name));
        }
        // half an hour of a blade that gets blunt soon: none of the whetstones stays in the pouch for nothing
        for (const auto& [name, against] : {std::pair("Melting Wail", "White Fatalis"), std::pair("Twin Kut-Ku+", "White Fatalis")}) {
            const user_data::target& fatalis = game.monster_named(against);
            const user_data::attacker weapon = user_data::attacker_with(game.weapon_stats_of(game.get_weapons().find(name).value().get_id()), {}, {}).with_defence(500);
            const damage_result long_fight = user_data::five_minutes(weapon, fatalis.in_rank(fatalis.get_ranks().back().get_rank()), game.get_moves());
            check(long_fight.get_sharpenings() >= 18 && long_fight.get_sharpenings() <= 20, std::format("{} takes {} whetstones in {:.1f} minutes", name, long_fight.get_sharpenings(), long_fight.get_frames() / 1800));
        }
    }

    void songs_of_every_horn(const user_data::loaded_game& game) {
        const auto names = [&game](const std::vector<int>& notes) {
            const std::vector<user_data::song> songs = user_data::playable_songs(notes, game.get_moves().get_songs());
            check(std::ranges::is_sorted(songs, {}, &user_data::song::get_effect), "by the effect");
            return songs | std::views::transform(&user_data::song::get_name) | std::ranges::to<std::vector<std::string>>();
        };
        check(names({1, 3, 5}) == std::vector<std::string>{"Movement Speed Up", "Attack Up [Lo]", "Health Inc [Lo]", "Wind Reduce", "No Stamina Loss [Lo]"}, "the songs of white, blue and red");
        check(std::ranges::contains(names({2, 3, 5}), std::string("Attack Up [Hi]")) && !std::ranges::contains(names({2, 3, 5}), std::string("Attack Up [Lo]")), "the songs of purple, blue and red");
        check(names({}).empty(), "no songs without notes");
        for (const data_structures::weapon& weapon : game.get_weapons().get_weapons()) {
            const std::vector<int>& notes = game.weapon_stats_of(weapon.get_id()).get_notes();
            const bool horn = weapon.get_class() == data_structures::weapon_class::hunting_horn;
            const std::vector<std::string> songs = names(notes);
            check(horn ? notes.size() == 3 && !songs.empty() : notes.empty(), "the notes of " + weapon.get_name());
            // so a song needs only one line of the tooltip
            check(std::set(songs.begin(), songs.end()).size() == songs.size(), "every effect once: " + weapon.get_name());
            check(std::ranges::all_of(notes, [&](const int note) { return game.get_note_colours().contains(note); }), "the colours of " + weapon.get_name());
        }
    }

    // what the tooltip adds up is what the window shows
    void parts_of_every_weapon(const user_data::loaded_game& game, const weapon_class kind) {
        for (const std::optional<std::string>& name : {std::optional<std::string>("Rathian"), std::optional<std::string>("Diablos"), std::optional<std::string>()}) {
            const user_data::target& monster = game.monster_named(name);
            for (const data_structures::weapon& weapon : game.get_weapons().get_weapons() | std::views::filter([&](const data_structures::weapon& one) { return one.get_class() == kind; })) {
                const user_data::damage_result result = user_data::five_minutes(user_data::attacker_with(game.weapon_stats_of(weapon.get_id()), {}, {}), monster, game.get_moves());
                const std::vector<user_data::damage_part> parts = user_data::parts_of(result);
                const std::string where = weapon.get_name() + " on " + monster.get_name();
                check(result.get_per_minute() > 0 && user_data::total_of(parts) == result.get_per_minute(), "the parts add up: " + where);
                check(std::ranges::all_of(parts, [](const user_data::damage_part& one) { return one.get_amount() != 0 || !one.get_name().empty(); }), "no empty part: " + where);
                const bool gun = data_structures::is_bowgun(weapon.get_class());
                check(std::ranges::all_of(parts, [&](const user_data::damage_part& one) { return (one.get_source() == damage_source::ammo || one.get_source() == damage_source::coatings) == !one.get_name().empty() && (one.get_count() > 0) == !one.get_name().empty(); })
                          && std::ranges::contains(parts, damage_source::ammo, &user_data::damage_part::get_source) == gun, "only ammo and coatings have names: " + where);
                check((result.get_reloads() > 0) == gun, "every bowgun reloads: " + where);
                check(result.get_sharpenings() <= 20, "a hunter carries 20 whetstones: " + where);
            }
        }
    }

    // one from every fifth of the class, one with poison, one with fire and those a rare skill helps
    std::vector<user_data::weapon_stats> samples_of(const user_data::loaded_game& game, const weapon_class kind) {
        const std::set<std::string> rare = {"Worn Great Sword", "Tiger Agito", "Amezari Hammer+", "Rampart", "Odyssey", "Great Demon Halberd", "Handmade Frog", "Bone Shooter", "Shooter's Barrel", "Shotgun (Azure)", "Hunter's Bow I", "Wild Bow I", "Defect Swordfish Bow"};
        std::vector<user_data::weapon_stats> out;
        const auto all = weapons_of(game, {kind});
        std::set<weapon_attribute> seen;
        for (std::size_t place = 0; place < all.size(); place++) {
            const auto& [name, stats] = all.at(place);
            bool wanted = place % (all.size() / 5) == 0 || rare.contains(name);
            for (const attribute_value& one : stats.get_attributes()) {
                wanted |= (one.get_kind() == weapon_attribute::poison || one.get_kind() == weapon_attribute::fire) && seen.insert(one.get_kind()).second;
            }
            if (wanted) {
                out.push_back(stats);
            }
        }
        return out;
    }

    // a better weapon is never worse, and a monster that moves is never easier
    constexpr std::size_t better_groups = 6;

    void better_weapons_do_more(const user_data::loaded_game& game, const weapon_class kind, const std::size_t group) {
        constexpr int attack_up = 77;
        constexpr int sharpness_1 = 29;
        constexpr double search = 0.997; // the search leaves out a little
        constexpr double timing = 0.97; // a status that comes just before the end of a monster is lost
        constexpr double longer_hits = 0.95; // a better colour hits a hard part well, which holds the swing for longer
        const std::vector<user_data::weapon_stats> samples = samples_of(game, kind);
        const auto damage = [&](const attacker& one, const user_data::target& against) { return in_five_minutes(user_data::five_minutes(one, against, game.get_moves())); };
        // a monster keeps where the shots hit it, which takes long to find, so each is made once for all the weapons
        for (std::size_t place = group; place < game.get_monsters().size(); place += better_groups) {
            const user_data::target& one_of_all = game.get_monsters().at(place);
            // some take more while they are angry, and killing one sooner can leave less of that time: without the rage more is never less
            const user_data::target monster = one_of_all.get_rage() && one_of_all.get_rage()->get_defence() > 1 ? one_of_all.with_statuses(one_of_all.get_statuses(), std::nullopt) : one_of_all;
            // a new monster is as easy to poison as the first one, so here the thresholds never grow
            const user_data::target not_moving = user_data::target(monster.get_name(), monster.get_parts(), monster.get_poison(), 0, monster.get_aims().get_body(),
                                                                   {user_data::rank_effect(user_data::hunt_rank::g, monster.get_rank().get_damage(), 1, std::make_shared<const user_data::body_motion>()).with_health(0, 0, 0)})
                                                     .with_statuses(monster.get_statuses(), std::nullopt);
            for (const user_data::weapon_stats& stats : samples) {
                const attacker weapon = user_data::attacker_with(stats, {}, {});
                const double plain = damage(weapon, monster);
                const std::string where = std::format("{} with {} attack on {}", user_data::class_name(kind), stats.get_attack(), monster.get_name());
                const double still = damage(weapon, not_moving);
                check(plain > 0 && plain <= still * (2 - search), std::format("{}: {:.1f}, standing {:.1f}", where, plain, still));
                const auto no_less = [&](const std::string_view what, const attacker& better, const double least) {
                    const double done = damage(better, monster);
                    check(done >= plain * least, std::format("{}: {} does {:.1f} instead of {:.1f}", where, what, done, plain));
                };
                no_less("more attack", weapon.with_attack(weapon.get_attack() + 10), timing);
                no_less("Attack Up", user_data::attacker_with(stats, {attack_up}, {}), timing);
                if (stats.get_sharpness()) {
                    no_less("Sharpness +1", user_data::attacker_with(stats, {sharpness_1}, {}), longer_hits);
                }
            }
        }
    }

    // every threshold said to change a class changes some value or the damage of it against one of these monsters, every other one nothing against the first
    constexpr int skill_quarters = 4;

    void skills_change_their_weapons(const user_data::loaded_game& game, const weapon_class kind, const int quarter) {
        constexpr int thresholds = 256 / skill_quarters;
        std::vector<user_data::target> monsters;
        for (const std::string_view name : {"Rathian", "Daimyo Hermitaur", "Black Gravios", "Akantor", "Lunastra", "One-Eared Yian Garuga", "Azure Rathalos", "Gold Rathian", "Blangonga", "Basarios", "Khezu", "Lao-Shan Lung", "Kushala Daora", "Gypceros", "White Fatalis", "Tigrex"}) {
            monsters.push_back(*std::ranges::find(game.get_monsters(), name, &user_data::target::get_name));
        }
        std::string wrong;
        const std::vector<user_data::weapon_stats> samples = samples_of(game, kind);
        // Guard Inc needs a shield
        const data_structures::bowgun_state state = kind == weapon_class::heavy_bowgun ? data_structures::bowgun_state(0, {data_structures::bowgun_attachment::shield}) : data_structures::bowgun_state();
        // not damage_with_skills, which asks changes_weapon itself
        const auto done = [&](const std::size_t sample, const std::size_t monster, const std::set<int>& reached) {
            constexpr int defence = 400; // the potions cost something
            const double out = in_five_minutes(user_data::five_minutes(user_data::attacker_with(samples.at(sample), reached, state).with_defence(defence), monsters.at(monster), game.get_moves()));
            if (!std::isfinite(out) || out <= 0) {
                wrong += std::format(" {} on {}", out, monsters.at(monster).get_name());
            }
            return out;
        };
        std::map<std::pair<std::size_t, std::size_t>, double> without; // skills, by the weapon and the monster
        const auto plain = [&](const std::size_t sample, const std::size_t monster) {
            const auto found = without.find({sample, monster});
            return found != without.end() ? found->second : without.emplace(std::pair(sample, monster), done(sample, monster, {})).first->second;
        };
        for (int threshold = quarter * thresholds; threshold < (quarter + 1) * thresholds; threshold++) {
            const bool said = user_data::changes_weapon(threshold, kind);
            // some of it is never the best ammo, bowguns_of_the_game and statuses_of_shots count what it does
            const bool coats = kind == weapon_class::bow && std::set{ids::paralysis_coating, ids::sleep_coating, ids::close_coating}.contains(threshold);
            if (coats || (data_structures::is_bowgun(kind) && user_data::adds_ammo(threshold))) {
                check(said, std::format("{} adds shots", threshold));
                continue;
            }
            const bool changed = std::ranges::any_of(std::views::iota(std::size_t{0}, samples.size()), [&](const std::size_t sample) {
                const user_data::weapon_in_set values = user_data::weapon_with_skills(samples.at(sample), {threshold}, {});
                // the others with weak wind and what only Guard Inc stops, which costs less with one weapon
                const std::size_t tried = said ? monsters.size() : sample == 0 ? 3 : 1;
                return values.get_plain() != values.get_with_skills() || std::ranges::any_of(std::views::iota(std::size_t{0}, tried), [&](const std::size_t monster) {
                    return done(sample, monster, {threshold}) != plain(sample, monster);
                });
            });
            if (changed != said) {
                wrong += std::format(" {}{}", changed ? "+" : "-", threshold);
            }
        }
        check(wrong.empty(), std::format("the skills of {}:{}", user_data::class_name(kind), wrong));
    }

    // MONSTER_ATTACK of monsters that attack in another way in the hard quests
    void attacks_of_the_game(const user_data::loaded_game& game) {
        const auto in_five = [&](const std::string_view name, const user_data::hunt_rank rank, const bool enraged, const bool far) {
            const user_data::target monster = game.monster_named(std::string(name)).in_rank(rank);
            double out = 0;
            for (std::size_t part = 0; part < monster.get_parts().size(); part++) {
                for (const user_data::attack_contact& one : monster.get_motion().attacks_at({enraged, far, part})) {
                    out += one.count;
                }
            }
            return out;
        };
        using user_data::hunt_rank;
        for (const auto& [rank, calm, rage, calm_far, rage_far] : {std::tuple(hunt_rank::low, 285.0, 472.5, 400.3, 479.1), std::tuple(hunt_rank::g, 311.3, 468.8, 393.8, 505.3)}) {
            const auto of = [&](const bool enraged, const bool far) { return in_five("Black Gravios", rank, enraged, far); };
            const std::string where = std::format("Black Gravios in rank {}", std::to_underlying(rank));
            near(of(false, false), calm, 0.1, where);
            near(of(true, false), rage, 0.1, where + ", angry");
            near(of(false, true), calm_far, 0.1, where + ", far away");
            near(of(true, true), rage_far, 0.1, where + ", angry, far away");
        }
        // it moves in the same way and only the attacks beside it are other ones
        near(in_five("Basarios", hunt_rank::low, false, false), 285, 0.1, "Basarios");
        near(in_five("Basarios", hunt_rank::g, false, false), 258.8, 0.1, "Basarios in rank G");
        near(in_five("Basarios", hunt_rank::low, true, false), 363.8, 0.1, "Basarios, angry");
        near(in_five("Basarios", hunt_rank::g, true, false), 333.8, 0.1, "Basarios in rank G, angry");
        // only its rage is another one in the hard quests
        near(in_five("Rajang", hunt_rank::low, false, false), 273.8, 0.1, "Rajang");
        near(in_five("Rajang", hunt_rank::g, false, false), 273.8, 0.1, "Rajang in rank G");
        near(in_five("Rajang", hunt_rank::low, true, false), 390.0, 0.1, "Rajang, angry");
        near(in_five("Rajang", hunt_rank::g, true, false), 382.5, 0.1, "Rajang in rank G, angry");
        check(in_five("Yama Tsukami", hunt_rank::g, false, false) == 0, "Yama Tsukami reaches nobody");
        // how strong they are, by the rank and the rage
        const user_data::target rathian = game.monster_named("Rathian");
        near(rathian.in_rank(hunt_rank::low).get_rank().get_attack(), 1.6, 0.01, "the attacks of Rathian in low rank");
        near(rathian.in_rank(hunt_rank::g).get_rank().get_attack(), 3.65, 0.01, "the attacks of Rathian in rank G");
        near(rathian.get_rage().value().get_attack(), 1.3, 1e-6, "the attacks of Rathian in rage");
        const std::span<const user_data::attack_contact> beside = rathian.get_motion().attacks_at({false, false, 0});
        check(std::ranges::max(beside, {}, &user_data::attack_contact::might).might > 40, "the attacks of Rathian take health");
    }

    // no skill against attacks costs time, and without the attacks nothing does
    void skills_against_attacks(const user_data::loaded_game& game, const weapon_class kind) {
        const move_book& book = game.get_moves();
        const user_data::weapon_stats stats = samples_of(game, kind).front();
        const auto with = [&](const std::set<int>& skills) {
            const attacker weapon = user_data::attacker_with(stats, skills, {});
            return kind == weapon_class::heavy_bowgun ? weapon.with_gun(*stats.get_bowgun(), false, true) : weapon;
        };
        const std::vector<std::pair<int, int>> better = {{0, ids::evade_1}, {ids::evade_1, ids::evade_2}, {0, ids::guard_1}, {ids::guard_1, ids::guard_2}, {ids::guard_minus_1, 0}, {ids::guard_minus_2, ids::guard_minus_1}, {0, ids::guard_inc},
                                                         {0, ids::earplug}, {ids::earplug, ids::high_grade_earplug}, {0, ids::low_wind}, {ids::low_wind, ids::high_wind}, {ids::high_wind, ids::dragon_wind}, {0, ids::quake}};
        const auto skills = [](const int one) { return one == 0 ? std::set<int>{} : std::set{one}; };
        double most = 0;
        for (const user_data::target& monster : game.get_monsters()) {
            const user_data::lost_time none = user_data::lost_times(with({}), monster.without_attacks(), book);
            for (std::size_t part = 0; part < monster.get_parts().size(); part++) {
                for (const fight_phase phase : {fight_phase::calm, fight_phase::rage}) {
                    const auto lost = [&](const int skill) { return user_data::lost_times(with(skills(skill)), monster, book).of(phase, part); };
                    const std::string where = std::format("{} beside part {} of {} in {}", user_data::class_name(kind), part, monster.get_name(), std::to_underlying(phase));
                    most = std::max(most, lost(0));
                    check(lost(0) >= 0 && lost(0) < 0.9 && none.of(phase, part) == 0, std::format("{} loses {:.3f}", where, lost(0)));
                    for (const auto& [worse, one] : better) {
                        check(lost(one) <= lost(worse) + 1e-12, std::format("{}: {} loses {:.3f}, {} only {:.3f}", where, one, lost(one), worse, lost(worse)));
                    }
                }
            }
        }
        check(most > 0.05, std::format("some monster attacks a {}: {:.3f}", user_data::class_name(kind), most));

        const user_data::target rathian = game.monster_named("Rathian");
        const auto done = [&](const user_data::target& monster) { return in_five_minutes(user_data::five_minutes(with({}), monster, book)); };
        check(done(rathian) < 0.999 * done(rathian.without_attacks()), std::format("the attacks of Rathian cost a {}: {:.1f} of {:.1f}", user_data::class_name(kind), done(rathian), done(rathian.without_attacks())));
        if (kind == weapon_class::bow) {
            // falls take half of the time, so the coatings last for more of the shots
            user_data::attack_contacts falls;
            for (const bool enraged : {false, true}) {
                falls[{enraged, true, 0}] = {{2, 30, false, 40, std::nullopt, 0.5 * 9000 / book.get("hurt.2")}};
            }
            const auto motion = std::make_shared<const user_data::body_motion>(user_data::body_motion({{1, true, lows{0}}}, {}).with_attacks(falls));
            const user_data::target one("", {target_part(0, 0, 50, 0, 0, 0, 0, 0)}, std::nullopt, 0, {}, {{user_data::hunt_rank::g, 1, 1, motion}});
            const attacker coated = attacker(kind, stats.get_attack(), 0, {}, std::nullopt, {}).with_bow(stats.get_shots(), user_data::bow_coatings({{user_data::coating_kind::power, false}}));
            const double half = in_five_minutes(user_data::five_minutes(coated, one, book));
            const double whole = in_five_minutes(user_data::five_minutes(coated, one.without_attacks(), book));
            check(half > 0.51 * whole && half < whole, std::format("half of the time does {:.1f} of {:.1f}", half, whole));
        }
        if (kind == weapon_class::heavy_bowgun) {
            const data_structures::bowgun_state shield(0, {data_structures::bowgun_attachment::shield});
            check(user_data::attacker_with(stats, {}, shield).has_shield() && !user_data::attacker_with(stats, {}, {}).has_shield(), "the shield of the bowgun");
        }
    }

    // the same as an attacker made by hand, with the stage, the barrel and the skills of the attack
    void damage_in_a_set(const user_data::loaded_game& game) {
        using data_structures::bowgun_attachment;
        using data_structures::bowgun_state;
        const user_data::target& rathian = *std::ranges::find(game.get_monsters(), std::string_view("Rathian"), &user_data::target::get_name);
        const auto stats_of = [&](const std::string& name) -> const user_data::weapon_stats& { return game.weapon_stats_of(game.get_weapons().find(name)->get_id()); };
        const auto by_hand = [&](const attacker& weapon) { return in_five_minutes(user_data::five_minutes(weapon, rathian, game.get_moves())); };
        const auto with = [&](const user_data::weapon_stats& stats, const std::set<int>& thresholds, const bowgun_state& state = {}) {
            return user_data::damage_with_skills(stats, thresholds, state, rathian, game.get_moves());
        };

        const user_data::weapon_stats& blade = stats_of("Teostra del Sol");
        // Attack Up (Medium), Critical Eye +1, Sharpness +1 and Element Attack Up
        const user_data::weapon_damage sharp = with(blade, {77, 32, 29, ids::element_up});
        const std::vector<attribute_value> raised = {{blade.get_attributes().front().get_kind(), static_cast<int>(static_cast<float>(blade.get_attributes().front().get_value()) * 1.2F)}};
        const user_data::weapon_sharpness longer(blade.get_sharpness()->get_level() + 1, blade.get_sharpness()->get_bounds());
        near(sharp.get_with_skills().get_damage().get_total(),
             by_hand({blade.get_class(), blade.get_attack() + 15, blade.get_affinity() + 10, raised, longer, {77, 32, 29, ids::element_up}}), 0, "a blade with skills");
        near(sharp.get_plain().get_damage().get_total(), by_hand({blade.get_class(), blade.get_attack(), blade.get_affinity(), blade.get_attributes(), blade.get_sharpness(), {}}), 0,
             "the same blade without them");

        // Adrenaline +2 and Emboldened, the attack is cut to a whole number after Attack Up
        const auto raised_attack = [](const int attack) { return static_cast<int>(static_cast<float>(attack) * 1.3F); };
        const user_data::weapon_stats& gun = stats_of("Raven Heirloom");
        for (const int skill : {ids::adrenaline_2, ids::emboldened}) {
            const user_data::weapon_damage low = with(blade, {77, skill});
            near(low.get_with_skills().get_damage().get_total(),
                 by_hand({blade.get_class(), raised_attack(blade.get_attack() + 15), blade.get_affinity(), blade.get_attributes(), blade.get_sharpness(), {77}}), 0, "a blade at low health");
            near(with(gun, {76, skill}).get_with_skills().get_damage().get_total(), by_hand(shooter(gun, {}, false, raised_attack(gun.get_attack() + 10 + gun.get_bowgun()->get_stage_attack().at(0)) - gun.get_attack())), 0,
                 "a bowgun at low health");
            check(low.is_at_low_health() && user_data::weapon_with_skills(blade, {77, skill}, {}).get_with_skills().get_attack() == raised_attack(blade.get_attack() + 15) * blade.get_attack_factor() / 100, "the attack shown is raised");
            // the song comes first
            const attacker singer(weapon_class::hunting_horn, 201, 0, {}, std::nullopt, {skill}, std::nullopt, {2, 3, 5});
            const user_data::move_book& book = game.get_moves();
            check(user_data::attack_in_fight(user_data::with_songs(singer, {1}, book)) == raised_attack(user_data::with_songs(singer, {1}, book).get_attack()), "after the songs");
            const attacker sung = user_data::with_songs(singer, {1}, book);
            user_data::damage_split whole;
            whole.add(damage_source::attack, 100);
            near(user_data::split_songs(whole, singer, sung).get(damage_source::attack), 100.0 * raised_attack(201) / raised_attack(sung.get_attack()), 1e-9, "the share of the songs");
            // ammo whose fire comes from the attack
            const user_data::target soft("", {{0, 0, 1, 100, 0, 0, 0, 0}}, std::nullopt);
            const auto flaming = [&](const attacker& weapon) { return user_data::five_minutes(weapon, soft, book).get_damage().get(damage_source::element); };
            const int raise = raised_attack(gun.get_attack()) - gun.get_attack();
            check(flaming(shooter(gun, {skill})) > flaming(shooter(gun, {})), "the element of ammo is raised");
            near(flaming(shooter(gun, {skill})), flaming(shooter(gun, {}, false, raise)), 0, "the element of ammo at low health");
        }
        // the skills of the set can raise its defence too
        const auto worn = [&](const std::set<int>& thresholds, const user_data::worn_defence& defence) {
            return user_data::damage_with_skills(blade, thresholds, {}, rathian, game.get_moves(), false, defence);
        };
        const auto by_defence = [&](const std::optional<int> defence) { return by_hand(user_data::attacker_with(blade, {}, {}).with_defence(defence)); };
        const user_data::weapon_damage armored = worn({}, {200, 500});
        near(in_five_minutes(armored.get_plain()), by_defence(200), 0, "the damage with a defence of 200");
        near(in_five_minutes(armored.get_with_skills()), by_defence(500), 0, "the damage with a defence of 500");
        check(by_defence(200) < by_defence(500) && by_defence(500) < by_defence(std::nullopt), "less health is lost with more defence");
        for (const int skill : {ids::quick_eating, ids::recovery_up}) {
            const user_data::weapon_damage healed = worn({skill}, {200, 200});
            check(in_five_minutes(healed.get_plain()) < in_five_minutes(healed.get_with_skills()), std::format("{} heals faster", skill));
        }

        // Adrenaline +1 raises the defence, no one fights at the health Worry needs
        check(!with(blade, {163}).is_at_low_health() && !with(blade, {165}).is_at_low_health(), "the other skills of Potential");

        const user_data::weapon_damage silent = with(gun, {76}, bowgun_state(2, {bowgun_attachment::silencer}));
        const int upgraded = gun.get_bowgun()->get_stage_attack().at(2);
        near(silent.get_with_skills().get_damage().get_total(), by_hand(shooter(gun, {76}, true, upgraded + 10)), 1e-6, "a bowgun of stage 3 with a silencer");
        near(silent.get_plain().get_damage().get_total(), by_hand(shooter(gun, {}, true, upgraded)), 0, "the same bowgun without skills");
        const int barrel = gun.get_attack() / 10;
        near(with(gun, {}, bowgun_state(0, {bowgun_attachment::power_barrel})).get_plain().get_damage().get_total(),
             by_hand(attacker(gun.get_class(), gun.get_attack() + gun.get_bowgun()->get_stage_attack().at(0) + barrel, gun.get_affinity(), gun.get_attributes(), std::nullopt, {}).with_gun(gun.get_bowgun()->with_barrel(), false)), 0, "a power barrel");

        const user_data::weapon_stats& bow = stats_of("Dragonhead Harp III");
        near(with(bow, {ids::capacity_up}).get_with_skills().get_damage().get_total(), by_hand(shooter(bow, {ids::capacity_up})), 0, "a bow with Capacity Up");
        const user_data::weapon_stats horn = weapons_of(game, {weapon_class::hunting_horn}).back().second;
        near(with(horn, {}).get_plain().get_damage().get_total(),
             by_hand({horn.get_class(), horn.get_attack(), horn.get_affinity(), horn.get_attributes(), horn.get_sharpness(), {}, std::nullopt, horn.get_notes()}), 0, "a horn plays its songs");
    }

    int finish() {
        std::cout << checks - failures << "/" << checks << " checks passed\n";
        return failures > 0 ? 1 : 0;
    }

    // what takes long goes by class, so that no part takes much longer than the others
    int game_part(const user_data::loaded_game& game, test_support::test_choice choice) {
        const move_book& book = game.get_moves();
        std::vector<std::pair<std::string, std::function<void()>>> tests;
        for (int number = std::to_underlying(weapon_class::bow); number >= 0; number--) {
            const auto kind = static_cast<weapon_class>(number);
            const std::string name = user_data::class_name(kind);
            for (int quarter = 0; quarter < skill_quarters; quarter++) {
                tests.emplace_back(std::format("skills of {} {}/{}", name, quarter + 1, skill_quarters), [&, kind, quarter] { skills_change_their_weapons(game, kind, quarter); });
            }
            tests.emplace_back("attacks against " + name, [&, kind] { skills_against_attacks(game, kind); });
            for (std::size_t group = 0; group < better_groups; group++) {
                tests.emplace_back(std::format("better {} {}/{}", name, group + 1, better_groups), [&, kind, group] { better_weapons_do_more(game, kind, group); });
            }
            tests.emplace_back("parts of " + name, [&, kind] { parts_of_every_weapon(game, kind); });
            if (!is_shooter(kind)) {
                tests.emplace_back("time to sharpen " + name, [&, kind] { best_time_to_sharpen(game, kind, {}); });
                tests.emplace_back("time to sharpen " + name + " with Blunt", [&, kind] { best_time_to_sharpen(game, kind, {ids::blunt}); });
                tests.emplace_back("best part for " + name, [&, kind] { best_part_of_the_monster(game, kind); });
                tests.emplace_back("longer bars of " + name, [&, kind] { longer_bars(game, kind); });
            }
            tests.emplace_back("poison of " + name, [&, kind] { is_shooter(kind) ? poison_of_shots(game, kind) : poison_on_blades(game, kind); });
        }
        tests.append_range(std::vector<std::pair<std::string, std::function<void()>>>{
            {"data", [&] { data_of_the_game(game); }}, {"attacks of the game", [&] { attacks_of_the_game(game); }}, {"hits below a part", [&] { hits_below_a_part(book); }}, {"two hits at once", [&] { two_hits_at_once(book); }}, {"parts in the air", [&] { parts_in_the_air(game); }}, {"targets of the game", [&] { targets_of_the_game(game); }}, {"courses of the game", [&] { courses_of_the_game(game); }}, {"statuses of blades", [&] { statuses_of_blades(game); }}, {"statuses of shots", [&] { statuses_of_shots(game); }}, {"close range coating", [&] { close_range_coating(game); }}, {"fights of monsters", [&] { fights_of_monsters(game); }}, {"chains", [&] { chains_of_the_game(book); }}, {"whetstone stops", [&] { whetstone_stops(book); }}, {"price of the bar", [&] { price_of_the_bar(book); }}, {"wear between whetstones", [&] { wear_between_whetstones(book); }}, {"gauges", [&] { gauges_of_the_game(book); }}, {"shells", [&] { shells_of_the_game(book); }},
            {"gauge kept level", [&] { gauge_kept_level(game); }}, {"whole fights", [&] { fights_take_five_minutes(game); }}, {"demon mode", [&] { demon_mode(book); }}, {"sharpening", [&] { sharpening(game); }}, {"drawn slashes", [&] { drawn_slashes(game); }}, {"drawn attacks", [&] { drawn_attacks(game); }}, {"effects of songs", [&] { effects_of_songs(book); }},
            {"recitals", [&] { recitals(book); }}, {"lengths of songs", [&] { lengths_of_songs(book); }}, {"songs in a fight", [&] { songs_in_a_fight(game); }}, {"bows", [&] { bows_of_the_game(game); }},
            {"shots at monsters", [&] { shots_at_monsters(game); }}, {"parts of bodies", [&] { parts_of_bodies(game); }}, {"close parts", [&] { close_parts_are_searched(game); }}, {"ammo", [&] { ammo_of_the_game(book); }}, {"bowguns", [&] { bowguns_of_the_game(game); }}, {"deviation", [&] { deviation_of_the_game(game); }},{"amounts of poison", [&] { amounts_of_poison(game); }}, {"damage in a set", [&] { damage_in_a_set(game); }},
            {"songs of every horn", [&] { songs_of_every_horn(game); }}, {"blunt blades", [&] { blunt_blades_are_sharpened(game); }}});
        for (std::size_t group = 0; group < monster_groups; group++) {
            tests.emplace_back(std::format("ammo at every monster {}/{}", group + 1, monster_groups), [&, group] { ammo_at_every_monster(game, group); });
        }
        for (std::size_t group = 0; group < usual_groups; group++) {
            tests.emplace_back(std::format("shots without a monster {}/{}", group + 1, usual_groups), [&, group] { shots_without_a_monster(game, group); });
        }
        for (const auto& [name, test] : tests) {
            if (choice.takes(name)) {
                const auto start = std::chrono::steady_clock::now();
                test();
                std::cout << std::format("{}: {:.1f} s\n", name, std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count());
            }
        }
        check(choice.is_complete(), "every name is a test and every part has one");
        return finish();
    }
}

int main(const int argc, char** argv) {
    try {
        if (argc > 1 && std::string_view(argv[1]) == "--game") {
            std::optional<test_support::test_choice> choice = test_support::test_choice::from({argv + 2, argv + argc});
            if (!choice) {
                std::cout << "--part is a number of all, as 2/32\n";
                return 1;
            }
            const char* file = std::getenv("SETSMITH_DB");
            if (file == nullptr || !std::filesystem::exists(file)) {
                std::cout << "SETSMITH_DB names no game data\n";
                return skipped;
            }
            const user_data::loaded_game game = user_data::loaded_game::load(file);
            return game_part(game, std::move(*choice));
        }
        one_hit();
        critical_hits();
        two_swords();
        hard_parts();
        wear_of_a_blade();
        parts_add_up();
        unknown_names();
        best_of_two_circles();
        large_sums_end();
        a_chain_that_keeps_the_gauge();
        shares_within_limits();
        one_shot();
        shots_fly_as_in_the_game();
        skills_steady_the_shots();
        shots_get_as_high_as_they_fly();
        shots_through_a_body();
        threads_share_their_work();
        threads_find_the_same_aims();
        bombs_beside_a_body();
        shells_beside_the_lance();
        poison_builds_up();
        poison_frame_by_frame();
        parts_are_whole();
        parts_are_of_a_minute();
        parts_name_the_coatings();
        targets_that_move();
        answers_to_an_attack();
        health_takes_time();
        rank_and_rage_hurt_more();
        attacks_take_time();
        fights_from_event_to_event();
        fights_are_mixed();
        return finish();
    }
    catch (const std::exception& error) {
        std::cout << "FAIL " << error.what() << "\n";
        return 1;
    }
}
