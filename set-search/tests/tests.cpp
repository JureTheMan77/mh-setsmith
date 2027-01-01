//
// tests for the pure rules and the data structures, no database is touched
//

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <format>
#include <fstream>
#include <functional>
#include <iostream>
#include <limits>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <random>
#include <set>
#include <sstream>
#include <stdexcept>
#include <streambuf>
#include <string>
#include <thread>
#include <tuple>
#include <utility>
#include <vector>
#include <sqlite3.h>

#include "cli/argument_parser.h"
#include "data_structures/armor_piece.h"
#include "data_structures/armor_piece_record.h"
#include "data_structures/armor_costs.h"
#include "data_structures/armor_set.h"
#include "data_structures/bowgun_refit.h"
#include "data_structures/decoration.h"
#include "data_structures/exclusions.h"
#include "data_structures/felyne_quest.h"
#include "data_structures/game_data.h"
#include "data_structures/recipe_book.h"
#include "data_structures/skill_names.h"
#include "data_structures/skill_with_thresholds.h"
#include "data_structures/decoration_costs.h"
#include "data_structures/weapon_tree.h"
#include "search_logic/completion_front.h"
#include "search_logic/result_text.h"
#include "search_logic/condition_branches.h"
#include "search_logic/console_listener.h"
#include "search_logic/defence_ranking.h"
#include "search_logic/exclusion_filter.h"
#include "search_logic/partial_set.h"
#include "search_logic/piece_group.h"
#include "search_logic/piece_pool.h"
#include "search_logic/piece_profile.h"
#include "search_logic/search.h"
#include "search_logic/search_bounds.h"
#include "search_logic/search_request.h"
#include "search_logic/search_rules.h"
#include "search_logic/solution_store.h"
#include "search_logic/stat_altering_skills.h"
#include "search_logic/threshold_group.h"
#include "common/database_location.h"
#include "common/free_memory.h"
#include "common/sqlite_database.h"
#include "common/sqlite_error.h"
#include "common/sqlite_statement.h"
#include "common/schema_version.h"
#include "db/controller.h"
#include "game/description_reader.h"
#include "game/game_data.h"
#include "game/icon_sheet.h"
#include "game/save_keys.h"
#include "game/weapon_properties.h"
#include "model/model.h"
#include "common/string_tools.h"
#include "sql/database.h"
#include "sql/statements.h"
#include "import/importer.h"
#include "import/line_stream.h"
#include "util/bytes.h"
#include "in_parallel.h"
#include "printed_search.h"

namespace {
    std::atomic<int> failures = 0;
    std::atomic<int> checks = 0;
    std::mutex report_lock;

    void check(const bool condition, const std::string& what, const int line) {
        checks++;
        if (!condition) {
            failures++;
            const std::scoped_lock lock(report_lock);
            std::cerr << "FAIL (line " << line << "): " << what << "\n";
        }
    }

#define CHECK(expression) check((expression), #expression, __LINE__)

    // false when the test threw, the exception written to errors, the working directory as before either way
    bool run_one(const std::string& name, const std::function<void()>& test, std::ostream& errors) {
        const std::filesystem::path directory = std::filesystem::current_path();
        bool ran = false;
        try {
            test();
            ran = true;
        }
        catch (const std::exception& error) {
            errors << "FAIL (" << name << "): unexpected exception: " << error.what() << "\n";
        }
        catch (...) {
            errors << "FAIL (" << name << "): unexpected exception\n";
        }
        std::filesystem::current_path(directory);
        return ran;
    }

    // a test that throws counts as one failed check, the next test still runs
    void run(const std::string& name, const std::function<void()>& test, std::ostream& errors = std::cerr) {
        const auto start = std::chrono::steady_clock::now();
        if (!run_one(name, test, errors)) {
            checks++;
            failures++;
        }
        if (const std::chrono::duration<double> took = std::chrono::steady_clock::now() - start; took.count() >= 1) {
            std::cout << std::format("{}: {:.1f} s\n", name, took.count());
        }
    }

#define RUN(test, ...) run(#test, [&] { test(__VA_ARGS__); })

    void run_one_reports_an_exception_and_goes_on() {
        std::ostringstream errors;
        CHECK(!run_one("thrower", [] { throw std::runtime_error("broken"); }, errors));
        CHECK(errors.str() == "FAIL (thrower): unexpected exception: broken\n");
        std::ostringstream other;
        CHECK(!run_one("number", [] { throw 7; }, other));
        CHECK(other.str() == "FAIL (number): unexpected exception\n");
        std::ostringstream quiet;
        CHECK(run_one("fine", [] {}, quiet));
        CHECK(quiet.str().empty());
    }

    void run_counts_a_thrown_test_as_one_failure() {
        const int checks_before = checks;
        const int failures_before = failures;
        std::ostringstream errors;
        run("thrower", [] { throw std::runtime_error("broken"); }, errors);
        const bool counted = checks == checks_before + 1 && failures == failures_before + 1;
        run("fine", [] {}, errors);
        const bool fine_not_counted = checks == checks_before + 1 && failures == failures_before + 1;
        // the throw was on purpose, it must not fail this run
        checks = checks_before;
        failures = failures_before;
        CHECK(counted);
        CHECK(fine_not_counted);
        CHECK(errors.str() == "FAIL (thrower): unexpected exception: broken\n");
    }

    using search_logic::hunter_class;
    using search_logic::hunter_sex;
    using search_logic::search_request;
    using search_logic::threshold_group;
    using tests::in_parallel;

    bool throws(const std::function<void()>& action) {
        try {
            action();
        }
        catch (const std::exception&) {
            return true;
        }
        return false;
    }

    // reached thresholds with a negative value, the penalties finalize found
    int negative_thresholds_of(const data_structures::armor_set& set) {
        return static_cast<int>(std::ranges::count_if(set.get_reached_thresholds(), [](const data_structures::skill_threshold& threshold) { return threshold.get_value() < 0; }));
    }

    // one directory per run, so that two runs at the same time do not share files
    const std::filesystem::path run_directory = std::filesystem::temp_directory_path() / ("mhfu-tests-" + std::to_string(std::random_device()()));

    // a fresh empty directory per test, so that no run sees files of an earlier one
    std::filesystem::path fresh_directory(const std::string& name) {
        const std::filesystem::path directory = run_directory / name;
        std::filesystem::remove_all(directory);
        std::filesystem::create_directories(directory);
        return directory;
    }

    void run_one_restores_the_working_directory() {
        const std::filesystem::path start = std::filesystem::current_path();
        std::ostringstream errors;
        CHECK(!run_one("mover", [] {
            std::filesystem::current_path(fresh_directory("moved"));
            throw std::runtime_error("lost");
        }, errors));
        CHECK(std::filesystem::current_path() == start);
        CHECK(run_one("quiet mover", [] { std::filesystem::current_path(fresh_directory("moved")); }, errors));
        CHECK(std::filesystem::current_path() == start);
        std::filesystem::current_path(start);
    }

    const int TORSO_INC_SKILL = 99;

    std::shared_ptr<const data_structures::armor_piece> make_piece(const int id, const int type_id, const int defence, const int decoration_slots, std::map<int, int> skills) {
        return std::make_shared<data_structures::armor_piece>(id, type_id, "piece " + std::to_string(id), defence, 0, 0, 0, 0, 0, decoration_slots, std::move(skills));
    }

    void test_slot_rules() {
        CHECK(search_logic::has_space_for_decoration_of_size(1, 0, 0, 1));
        CHECK(search_logic::has_space_for_decoration_of_size(2, 0, 0, 1));
        CHECK(search_logic::has_space_for_decoration_of_size(3, 0, 0, 1));
        CHECK(!search_logic::has_space_for_decoration_of_size(2, 5, 0, 0));
        CHECK(!search_logic::has_space_for_decoration_of_size(3, 5, 5, 0));
        CHECK(!search_logic::has_space_for_decoration_of_size(4, 5, 5, 5));

        // a 1 slot decoration takes a 1 slot when there is one
        int free_1 = 2, free_2 = 1, free_3 = 1;
        search_logic::consume_decoration_slot(1, free_1, free_2, free_3);
        CHECK(free_1 == 1 && free_2 == 1 && free_3 == 1);

        // otherwise it splits a 2 slot into a 1 slot
        free_1 = 0, free_2 = 1, free_3 = 0;
        search_logic::consume_decoration_slot(1, free_1, free_2, free_3);
        CHECK(free_1 == 1 && free_2 == 0 && free_3 == 0);

        // and a 3 slot into a 2 slot
        free_1 = 0, free_2 = 0, free_3 = 1;
        search_logic::consume_decoration_slot(1, free_1, free_2, free_3);
        CHECK(free_1 == 0 && free_2 == 1 && free_3 == 0);

        // a 2 slot decoration in a 3 slot leaves a 1 slot
        free_1 = 0, free_2 = 0, free_3 = 1;
        search_logic::consume_decoration_slot(2, free_1, free_2, free_3);
        CHECK(free_1 == 1 && free_2 == 0 && free_3 == 0);

        // a 3 slot decoration uses the whole slot
        free_1 = 0, free_2 = 0, free_3 = 1;
        search_logic::consume_decoration_slot(3, free_1, free_2, free_3);
        CHECK(free_1 == 0 && free_2 == 0 && free_3 == 0);
    }

    void test_threshold_rules() {
        CHECK(search_logic::is_threshold_reached(10, 10));
        CHECK(search_logic::is_threshold_reached(15, 10));
        CHECK(!search_logic::is_threshold_reached(9, 10));
        // a negative threshold is reached from the other direction
        CHECK(search_logic::is_threshold_reached(-20, -20));
        CHECK(search_logic::is_threshold_reached(-25, -20));
        CHECK(!search_logic::is_threshold_reached(-19, -20));
        CHECK(!search_logic::is_threshold_reached(5, -20));
    }

    void test_combination_key() {
        const std::vector<std::uint8_t> one_of_first = {1, 0, 0};
        const std::vector<std::uint8_t> two_of_first = {2, 0, 0};
        const std::vector<std::uint8_t> one_of_third = {0, 0, 1};
        const std::vector<std::uint8_t> none = {0, 0, 0};

        CHECK(search_logic::combination_key(one_of_first, none) == search_logic::combination_key(one_of_first, none));
        CHECK(search_logic::combination_key(one_of_first, none) != search_logic::combination_key(two_of_first, none));
        CHECK(search_logic::combination_key(one_of_first, none) != search_logic::combination_key(one_of_third, none));
        // the same decoration in the plate is a different combination
        CHECK(search_logic::combination_key(one_of_first, none) != search_logic::combination_key(none, one_of_first));
        // an empty combination is still a valid key
        CHECK(!search_logic::combination_key(none, none).empty());
    }

    void test_combination_key_tells_plate_from_slot() {
        std::vector<std::uint8_t> one(300, 0);
        one.at(0) = 1;
        std::vector<std::uint8_t> two(300, 0);
        two.at(0) = 2;
        const std::vector<std::uint8_t> none(300, 0);
        CHECK(search_logic::combination_key(one, one) != search_logic::combination_key(two, none));
        CHECK(search_logic::combination_key(one, one) != search_logic::combination_key(one, none));
    }

    void test_combination_key_needs_equal_lengths() {
        const std::vector<std::uint8_t> three(3, 0);
        const std::vector<std::uint8_t> two(2, 0);
        CHECK(throws([&] { (void) search_logic::combination_key(three, two); }));
        CHECK(!throws([&] { (void) search_logic::combination_key(three, three); }));
    }

    void test_combination_key_tells_far_index() {
        std::vector<std::uint8_t> far(300, 0);
        far.at(256) = 1;
        std::vector<std::uint8_t> near(300, 0);
        near.at(0) = 1;
        const std::vector<std::uint8_t> none(300, 0);
        CHECK(search_logic::combination_key(far, none) != search_logic::combination_key(near, none));
    }

    void test_strictest_threshold_per_skill() {
        const std::vector<data_structures::skill_threshold> thresholds = {
            {1, 10, "Attack Up (Small)", 10},
            {1, 11, "Attack Up (Large)", 20},
            {2, 20, "Survival", 10},
        };
        const std::vector<data_structures::skill_threshold> strictest = search_logic::strictest_threshold_per_skill(thresholds);
        CHECK(strictest.size() == 2);
        CHECK(strictest.at(0).get_skill_id() == 1 && strictest.at(0).get_value() == 20);
        CHECK(strictest.at(1).get_skill_id() == 2 && strictest.at(1).get_value() == 10);
    }

    void test_armor_set_slots_and_torso_inc() {
        // helmet 1 slot, plate 3 slots, gauntlets 2 slots, waist 0, leggings 1 slot, weapon 3 slots
        const auto helmet = make_piece(1, 1, 10, 1, {{1, 4}});
        const auto plate = make_piece(2, 2, 20, 3, {{1, 3}});
        const auto gauntlets = make_piece(3, 3, 30, 2, {});
        const auto waist = make_piece(4, 4, 40, 0, {});
        const auto leggings = make_piece(5, 5, 50, 1, {});

        const data_structures::armor_set set(helmet, plate, gauntlets, waist, leggings, 3, TORSO_INC_SKILL);
        CHECK(set.get_sum_defence() == 150);
        CHECK(set.get_torso_inc_factor() == 1);
        CHECK(!set.has_torso_inc());
        // helmet 1, leggings 1 -> two 1 slots, gauntlets -> one 2 slot, plate and weapon -> two 3 slots
        CHECK(set.get_free_1_slots() == 2 && set.get_free_2_slots() == 1 && set.get_free_3_slots() == 2);
        CHECK(set.get_free_plate_slots() == 0);
        // plate points count once without torso inc
        CHECK(set.sum_skill_points_of_skill(1) == 7);

        // the same set, but the gauntlets carry torso inc
        const auto torso_gauntlets = make_piece(6, 3, 30, 2, {{TORSO_INC_SKILL, 1}});
        const data_structures::armor_set torso_set(helmet, plate, torso_gauntlets, waist, leggings, 3, TORSO_INC_SKILL);
        CHECK(torso_set.has_torso_inc());
        CHECK(torso_set.get_torso_inc_factor() == 2);
        // the plate slots are now tracked separately
        CHECK(torso_set.get_free_plate_slots() == 3);
        CHECK(torso_set.get_free_1_slots() == 2 && torso_set.get_free_2_slots() == 1 && torso_set.get_free_3_slots() == 1);
        // plate points are doubled
        CHECK(torso_set.sum_skill_points_of_skill(1) == 4 + 3 * 2);
    }

    void test_calculate_skill_points_is_idempotent() {
        const auto helmet = make_piece(1, 1, 10, 0, {{1, 6}});
        const auto plate = make_piece(2, 2, 10, 0, {{1, 4}});
        const auto gauntlets = make_piece(3, 3, 10, 0, {});
        const auto waist = make_piece(4, 4, 10, 0, {});
        const auto leggings = make_piece(5, 5, 10, 0, {});
        const std::map<int, data_structures::decoration> no_decorations;

        data_structures::armor_set set(helmet, plate, gauntlets, waist, leggings, 0, TORSO_INC_SKILL);
        set.calculate_skill_points(no_decorations);
        CHECK(set.get_sum_skill_points().at(1) == 10);
        // calling it again must not accumulate
        set.calculate_skill_points(no_decorations);
        CHECK(set.get_sum_skill_points().at(1) == 10);
    }

    void test_finalize_reports_each_threshold_once() {
        const auto helmet = make_piece(1, 1, 10, 0, {{1, 6}});
        const auto plate = make_piece(2, 2, 10, 0, {{1, 4}});
        const auto gauntlets = make_piece(3, 3, 10, 0, {});
        const auto waist = make_piece(4, 4, 10, 0, {});
        const auto leggings = make_piece(5, 5, 10, 0, {});
        const std::map<int, data_structures::decoration> no_decorations;

        std::map<int, data_structures::skill_with_thresholds> all_skills;
        all_skills.emplace(1, data_structures::skill_with_thresholds(1, "Test Skill", {{1, 100, "Test Skill +1", 10}, {1, 101, "Test Skill +2", 20}}));

        data_structures::armor_set set(helmet, plate, gauntlets, waist, leggings, 0, TORSO_INC_SKILL);
        set.finalize(all_skills, no_decorations);
        const std::string once = set.to_string(no_decorations);
        // 10 points reach the first threshold but not the second
        CHECK(once.find("Test Skill +1") != std::string::npos);
        CHECK(once.find("Test Skill +2") == std::string::npos);

        // finalizing twice must give exactly the same picture, not doubled points and not duplicated thresholds
        set.finalize(all_skills, no_decorations);
        CHECK(set.to_string(no_decorations) == once);
        CHECK(set.get_sum_skill_points().at(1) == 10);
    }

    // GameFAQs "Armor Set List": Death Stench with Health -21 gives "Health -30", not "Health -10"
    void test_finalize_reports_the_strictest_threshold() {
        const auto helmet = make_piece(1, 1, 10, 0, {{1, -11}, {2, 21}});
        const auto plate = make_piece(2, 2, 10, 0, {{1, -10}, {2, 20}});
        const auto gauntlets = make_piece(3, 3, 10, 0, {});
        const auto waist = make_piece(4, 4, 10, 0, {});
        const auto leggings = make_piece(5, 5, 10, 0, {});
        const std::map<int, data_structures::decoration> no_decorations;

        std::map<int, data_structures::skill_with_thresholds> all_skills;
        // the database returns the thresholds sorted ascending by value
        all_skills.emplace(1, data_structures::skill_with_thresholds(1, "Health", {{1, 100, "Health -30", -20}, {1, 101, "Health -20", -15}, {1, 102, "Health -10", -10}}));
        all_skills.emplace(2, data_structures::skill_with_thresholds(2, "Attack", {{2, 200, "Attack Up (Small)", 10}, {2, 201, "Attack Up (Medium)", 15}, {2, 202, "Attack Up (Large)", 20}}));

        data_structures::armor_set set(helmet, plate, gauntlets, waist, leggings, 0, TORSO_INC_SKILL);
        set.finalize(all_skills, no_decorations);
        const std::string reported = set.to_string(no_decorations);
        // -21 points reach every negative threshold, only the strictest one may be reported
        CHECK(reported.find("Health -30") != std::string::npos);
        CHECK(reported.find("Health -20") == std::string::npos);
        CHECK(reported.find("Health -10") == std::string::npos);
        // the positive side must keep behaving the same way
        CHECK(reported.find("Attack Up (Large)") != std::string::npos);
        CHECK(reported.find("Attack Up (Medium)") == std::string::npos);
        CHECK(reported.find("Attack Up (Small)") == std::string::npos);
    }

    void test_armor_set_total_order() {
        const auto helmet_a = make_piece(1, 1, 10, 0, {});
        const auto helmet_b = make_piece(2, 1, 10, 0, {});
        const auto plate = make_piece(3, 2, 10, 0, {});
        const auto gauntlets = make_piece(4, 3, 10, 0, {});
        const auto waist = make_piece(5, 4, 10, 0, {});
        const auto leggings = make_piece(6, 5, 10, 0, {});
        const auto better_plate = make_piece(7, 2, 20, 0, {});

        const data_structures::armor_set a(helmet_a, plate, gauntlets, waist, leggings, 0, TORSO_INC_SKILL);
        const data_structures::armor_set b(helmet_b, plate, gauntlets, waist, leggings, 0, TORSO_INC_SKILL);
        const data_structures::armor_set stronger(helmet_a, better_plate, gauntlets, waist, leggings, 0, TORSO_INC_SKILL);

        // more defence always wins
        CHECK(a < stronger);
        CHECK(stronger > a);
        // equal defence must still give a strict order in exactly one direction
        CHECK((a < b) != (b < a));
        // and a set is never worse than itself
        CHECK(!(a < a));
        // at equal defence the higher piece ids, then the larger equipped and plate decorations are worse
        CHECK(b < a);
        data_structures::armor_set fewer = a;
        data_structures::armor_set more = a;
        fewer.set_equipped_decorations({{1, 1}});
        more.set_equipped_decorations({{1, 2}});
        CHECK(more < fewer);
        fewer.set_equipped_decorations({});
        more.set_equipped_decorations({});
        fewer.set_plate_decorations({{1, 1}});
        more.set_plate_decorations({{1, 2}});
        CHECK(more < fewer);
    }

    void test_trailing_signed_number() {
        CHECK(util::string_tools::trailing_signed_number("Defense +20") == 20);
        CHECK(util::string_tools::trailing_signed_number("Defense -40") == -40);
        CHECK(util::string_tools::trailing_signed_number("All Res -3") == -3);
        CHECK(util::string_tools::trailing_signed_number("Sharpness -1") == -1);
        // no space is needed before the sign
        CHECK(util::string_tools::trailing_signed_number("Reckless Abandon+1") == 1);
        // the sign is required, so a name that only happens to end in a digit gives nothing
        CHECK(!util::string_tools::trailing_signed_number("Attack Up (Large)").has_value());
        CHECK(!util::string_tools::trailing_signed_number("Combine Success -5%").has_value());
        CHECK(!util::string_tools::trailing_signed_number("Guts").has_value());
        CHECK(!util::string_tools::trailing_signed_number("20").has_value());
        CHECK(!util::string_tools::trailing_signed_number("").has_value());
        CHECK(!util::string_tools::trailing_signed_number("+").has_value());
        // more digits than an int can hold must not throw
        CHECK(!util::string_tools::trailing_signed_number("Defense +99999999999999999999").has_value());
    }

    const int DEFENCE_SKILL = 7;

    // the thresholds of the Defense skill as the database holds them, sorted ascending by value
    std::vector<data_structures::skill_threshold> defence_thresholds() {
        return {
            {DEFENCE_SKILL, 700, "Defense -40", -20}, {DEFENCE_SKILL, 701, "Defense -30", -15}, {DEFENCE_SKILL, 702, "Defense -20", -10},
            {DEFENCE_SKILL, 703, "Defense +20", 10}, {DEFENCE_SKILL, 704, "Defense +30", 15}, {DEFENCE_SKILL, 705, "Defense +40", 20}
        };
    }

    const int FIRST_RESISTANCE_SKILL = 40;

    // the six resistance skills without thresholds, which is all the search needs to start
    void add_resistance_skills(std::map<int, data_structures::skill_with_thresholds>& skills) {
        namespace names = data_structures::skill_names;
        int id = FIRST_RESISTANCE_SKILL;
        for (const std::string& name : {names::ALL_RESIST, names::FIRE_RES, names::WATER_RES, names::THUNDER_RES, names::ICE_RES, names::DRAGON_RES}) {
            skills.emplace(id, data_structures::skill_with_thresholds(id, name));
            id++;
        }
    }

    std::map<int, data_structures::skill_with_thresholds> skills_with_defence() {
        std::map<int, data_structures::skill_with_thresholds> all_skills;
        all_skills.emplace(DEFENCE_SKILL, data_structures::skill_with_thresholds(DEFENCE_SKILL, data_structures::skill_names::DEFENCE, defence_thresholds()));
        all_skills.emplace(TORSO_INC_SKILL, data_structures::skill_with_thresholds(TORSO_INC_SKILL, data_structures::skill_names::TORSO_INC));
        add_resistance_skills(all_skills);
        return all_skills;
    }

    // five pieces of ten defence each, carrying the given points of the Defense skill in total
    data_structures::armor_set set_with_defence_points(const int points) {
        const auto helmet = make_piece(1, 1, 10, 0, {{DEFENCE_SKILL, points}});
        const auto plate = make_piece(2, 2, 10, 0, {});
        const auto gauntlets = make_piece(3, 3, 10, 0, {});
        const auto waist = make_piece(4, 4, 10, 0, {});
        const auto leggings = make_piece(5, 5, 10, 0, {});
        return data_structures::armor_set(helmet, plate, gauntlets, waist, leggings, 0, TORSO_INC_SKILL);
    }

    void test_defence_counts_the_defense_skill() {
        const std::map<int, data_structures::skill_with_thresholds> all_skills = skills_with_defence();
        const std::map<int, data_structures::decoration> no_decorations;

        // without the skill the two numbers are the same
        data_structures::armor_set plain = set_with_defence_points(0);
        plain.finalize(all_skills, no_decorations);
        CHECK(plain.get_sum_defence() == 50);
        CHECK(plain.get_defence_from_skills() == 0);
        CHECK(plain.get_final_defence() == 50);
        // the breakdown is only printed when there is something to break down
        CHECK(plain.to_string(no_decorations).find("Defence: 50\n") != std::string::npos);

        // ten points reach Defense +20, so a quest gives 20 more than the equipment box shows
        data_structures::armor_set boosted = set_with_defence_points(10);
        boosted.finalize(all_skills, no_decorations);
        CHECK(boosted.get_sum_defence() == 50);
        CHECK(boosted.get_defence_from_skills() == 20);
        CHECK(boosted.get_final_defence() == 70);
        CHECK(boosted.to_string(no_decorations).find("Defence: 70 (pieces 50, skill +20)") != std::string::npos);

        // twenty points reach the strictest one, +40 and not +20
        data_structures::armor_set best = set_with_defence_points(20);
        best.finalize(all_skills, no_decorations);
        CHECK(best.get_final_defence() == 90);

        // the penalty side has to work the same way, and the strictest one counts there too
        data_structures::armor_set penalised = set_with_defence_points(-15);
        penalised.finalize(all_skills, no_decorations);
        CHECK(penalised.get_defence_from_skills() == -30);
        CHECK(penalised.get_final_defence() == 20);
        CHECK(penalised.to_string(no_decorations).find("Defence: 20 (pieces 50, skill -30)") != std::string::npos);

        // finalizing twice must not accumulate the effect
        penalised.finalize(all_skills, no_decorations);
        CHECK(penalised.get_defence_from_skills() == -30);

        // below the first threshold nothing changes
        data_structures::armor_set too_few = set_with_defence_points(9);
        too_few.finalize(all_skills, no_decorations);
        CHECK(too_few.get_final_defence() == 50);
    }

    const int ALL_RESIST_SKILL = 20;
    const int FIRE_RES_SKILL = 21;
    const int HEAT_RES_SKILL = 22;
    const int WATER_RES_SKILL = 23;
    const int THUNDER_RES_SKILL = 24;
    const int ICE_RES_SKILL = 25;
    const int DRAGON_RES_SKILL = 26;

    // a piece of ten defence with the given fire and water resistance and no slots
    std::shared_ptr<const data_structures::armor_piece> make_resistant_piece(const int id, const int type_id, const int fire, const int water, std::map<int, int> skills) {
        return std::make_shared<data_structures::armor_piece>(id, type_id, "piece " + std::to_string(id), 10, fire, 0, 0, water, 0, 0, std::move(skills));
    }

    // the resistance skills as the database holds them, with Heat Res as a look-alike that is not one
    std::map<int, data_structures::skill_with_thresholds> skills_with_resistances() {
        std::map<int, data_structures::skill_with_thresholds> all_skills;
        all_skills.emplace(ALL_RESIST_SKILL, data_structures::skill_with_thresholds(ALL_RESIST_SKILL, data_structures::skill_names::ALL_RESIST, {
            {ALL_RESIST_SKILL, 200, "All Res -10", -20}, {ALL_RESIST_SKILL, 201, "All Res -5", -15}, {ALL_RESIST_SKILL, 202, "All Res -3", -10},
            {ALL_RESIST_SKILL, 203, "All Res +3", 10}, {ALL_RESIST_SKILL, 204, "All Res +5", 15}, {ALL_RESIST_SKILL, 205, "All Res +10", 20}
        }));
        all_skills.emplace(FIRE_RES_SKILL, data_structures::skill_with_thresholds(FIRE_RES_SKILL, data_structures::skill_names::FIRE_RES, {
            {FIRE_RES_SKILL, 210, "Fire Res -10", -15}, {FIRE_RES_SKILL, 211, "Fire Res -5", -10},
            {FIRE_RES_SKILL, 212, "Fire Res +5", 10}, {FIRE_RES_SKILL, 213, "Fire Res +10", 15}
        }));
        all_skills.emplace(HEAT_RES_SKILL, data_structures::skill_with_thresholds(HEAT_RES_SKILL, "Heat Res", {{HEAT_RES_SKILL, 220, "Heat Cancel [Lo]", 10}}));
        // the other four element skills, with the two positive thresholds the database has
        const std::vector<std::tuple<int, std::string, std::string>> elements = {
            {WATER_RES_SKILL, data_structures::skill_names::WATER_RES, "Water Res"}, {THUNDER_RES_SKILL, data_structures::skill_names::THUNDER_RES, "Thunder Res"},
            {ICE_RES_SKILL, data_structures::skill_names::ICE_RES, "Ice Res"}, {DRAGON_RES_SKILL, data_structures::skill_names::DRAGON_RES, "Dragon Res"}
        };
        for (const auto& [id, name, prefix] : elements) {
            all_skills.emplace(id, data_structures::skill_with_thresholds(id, name, {{id, id * 10, prefix + " +5", 10}, {id, id * 10 + 1, prefix + " +10", 15}}));
        }
        all_skills.emplace(TORSO_INC_SKILL, data_structures::skill_with_thresholds(TORSO_INC_SKILL, data_structures::skill_names::TORSO_INC));
        return all_skills;
    }

    // the helmet has fire 2 and water 1 and carries the given skill points, the other pieces have no resistance
    data_structures::armor_set set_with_resistance_points(std::map<int, int> skills) {
        const auto helmet = make_resistant_piece(1, 1, 2, 1, std::move(skills));
        const auto plate = make_resistant_piece(2, 2, 0, 0, {});
        const auto gauntlets = make_resistant_piece(3, 3, 0, 0, {});
        const auto waist = make_resistant_piece(4, 4, 0, 0, {});
        const auto leggings = make_resistant_piece(5, 5, 0, 0, {});
        return data_structures::armor_set(helmet, plate, gauntlets, waist, leggings, 0, TORSO_INC_SKILL);
    }

    void test_resistance_counts_the_resistance_skills() {
        const std::map<int, data_structures::skill_with_thresholds> all_skills = skills_with_resistances();
        const std::map<int, data_structures::decoration> no_decorations;

        // without a skill the pieces alone count and the line stays as it was
        data_structures::armor_set plain = set_with_resistance_points({});
        plain.finalize(all_skills, no_decorations);
        CHECK(plain.get_final_fire_resistance() == 2 && plain.get_fire_resistance_from_skills() == 0);
        CHECK(plain.to_string(no_decorations).find("Fire resistance: 2\n") != std::string::npos);

        // Fire Res +5 raises fire only
        data_structures::armor_set fire = set_with_resistance_points({{FIRE_RES_SKILL, 10}});
        fire.finalize(all_skills, no_decorations);
        CHECK(fire.get_fire_resistance_from_skills() == 5 && fire.get_final_fire_resistance() == 7);
        CHECK(fire.get_water_resistance_from_skills() == 0);
        CHECK(fire.to_string(no_decorations).find("Fire resistance: 7 (pieces 2, skill +5)") != std::string::npos);

        // All Res +10 raises every element
        data_structures::armor_set all = set_with_resistance_points({{ALL_RESIST_SKILL, 20}});
        all.finalize(all_skills, no_decorations);
        CHECK(all.get_final_fire_resistance() == 12 && all.get_final_water_resistance() == 11 && all.get_final_ice_resistance() == 10);
        CHECK(all.get_final_thunder_resistance() == 10 && all.get_final_dragon_resistance() == 10);

        // All Res +3 and Fire Res +10 add up on fire
        data_structures::armor_set both = set_with_resistance_points({{ALL_RESIST_SKILL, 10}, {FIRE_RES_SKILL, 15}});
        both.finalize(all_skills, no_decorations);
        CHECK(both.get_fire_resistance_from_skills() == 13 && both.get_water_resistance_from_skills() == 3);

        // a penalty lowers the resistance, also below zero
        data_structures::armor_set burnt = set_with_resistance_points({{FIRE_RES_SKILL, -15}});
        burnt.finalize(all_skills, no_decorations);
        CHECK(burnt.get_final_fire_resistance() == -8);
        CHECK(burnt.to_string(no_decorations).find("Fire resistance: -8 (pieces 2, skill -10)") != std::string::npos);
        // finalizing twice must not accumulate the effect
        burnt.finalize(all_skills, no_decorations);
        CHECK(burnt.get_fire_resistance_from_skills() == -10);

        // Heat Res is about hot areas, not about fire resistance
        data_structures::armor_set heat = set_with_resistance_points({{HEAT_RES_SKILL, 10}});
        heat.finalize(all_skills, no_decorations);
        CHECK(heat.get_fire_resistance_from_skills() == 0);
    }

    void test_all_resist_adds_up_with_each_element_skill() {
        const std::map<int, data_structures::skill_with_thresholds> all_skills = skills_with_resistances();
        const std::map<int, data_structures::decoration> no_decorations;
        using bonus = std::function<int(const data_structures::armor_set&)>;
        const std::vector<std::pair<int, bonus>> elements = {
            {FIRE_RES_SKILL, [](const data_structures::armor_set& set) { return set.get_fire_resistance_from_skills(); }},
            {WATER_RES_SKILL, [](const data_structures::armor_set& set) { return set.get_water_resistance_from_skills(); }},
            {THUNDER_RES_SKILL, [](const data_structures::armor_set& set) { return set.get_thunder_resistance_from_skills(); }},
            {ICE_RES_SKILL, [](const data_structures::armor_set& set) { return set.get_ice_resistance_from_skills(); }},
            {DRAGON_RES_SKILL, [](const data_structures::armor_set& set) { return set.get_dragon_resistance_from_skills(); }}
        };
        for (const auto& [skill, raised] : elements) {
            // the element skill alone raises its element by 5 and no other
            data_structures::armor_set alone = set_with_resistance_points({{skill, 10}});
            alone.finalize(all_skills, no_decorations);
            // All Res +3 with the element skill: its element gets both, the other four All Res only
            data_structures::armor_set both = set_with_resistance_points({{ALL_RESIST_SKILL, 10}, {skill, 10}});
            both.finalize(all_skills, no_decorations);
            for (const auto& [other, read] : elements) {
                CHECK(read(alone) == (other == skill ? 5 : 0));
                CHECK(read(both) == (other == skill ? 8 : 3));
            }
            CHECK(raised(both) == 8);
        }
    }

    void test_unreadable_resistance_threshold_throws() {
        // the amount lives in the name, so a name it cannot read has to be an error and not a zero
        std::map<int, data_structures::skill_with_thresholds> unreadable;
        unreadable.emplace(TORSO_INC_SKILL, data_structures::skill_with_thresholds(TORSO_INC_SKILL, data_structures::skill_names::TORSO_INC));
        unreadable.emplace(FIRE_RES_SKILL, data_structures::skill_with_thresholds(FIRE_RES_SKILL, data_structures::skill_names::FIRE_RES, {{FIRE_RES_SKILL, 212, "Fire Res Up", 10}}));
        data_structures::armor_set fire = set_with_resistance_points({{FIRE_RES_SKILL, 10}});
        try {
            fire.finalize(unreadable, {});
            CHECK(false);
        }
        catch (const std::runtime_error&) {
            CHECK(true);
        }
    }

    void test_stat_altering_skills_needs_the_resistance_skills() {
        const std::map<int, data_structures::skill_with_thresholds> complete = skills_with_defence();
        CHECK(!throws([&] { (void) search_logic::stat_altering_skills{complete}; }));

        // a renamed resistance skill would silently drop its bonus, so each one missing has to stop the search
        for (int id = FIRST_RESISTANCE_SKILL; id < FIRST_RESISTANCE_SKILL + 6; id++) {
            std::map<int, data_structures::skill_with_thresholds> missing = complete;
            missing.erase(id);
            CHECK(throws([&] { (void) search_logic::stat_altering_skills{missing}; }));
        }

        // an unreadable amount has to stop it before the search starts, not in a worker
        std::map<int, data_structures::skill_with_thresholds> unreadable = complete;
        unreadable.erase(FIRST_RESISTANCE_SKILL + 1);
        unreadable.emplace(FIRST_RESISTANCE_SKILL + 1, data_structures::skill_with_thresholds(FIRST_RESISTANCE_SKILL + 1, data_structures::skill_names::FIRE_RES,
                                                                                              {{FIRST_RESISTANCE_SKILL + 1, 400, "Fire Res Up", 10}}));
        CHECK(throws([&] { (void) search_logic::stat_altering_skills{unreadable}; }));
    }

    void test_negative_thresholds_are_counted() {
        const std::map<int, data_structures::decoration> no_decorations;
        std::map<int, data_structures::skill_with_thresholds> all_skills = skills_with_defence();
        all_skills.emplace(1, data_structures::skill_with_thresholds(1, "Health", {{1, 100, "Health -30", -20}, {1, 101, "Health +20", 10}}));

        // Defense -20 from the helmet and Health -30 from the plate are two penalties
        const auto helmet = make_piece(1, 1, 10, 0, {{DEFENCE_SKILL, -10}});
        const auto plate = make_piece(2, 2, 10, 0, {{1, -20}});
        const auto gauntlets = make_piece(3, 3, 10, 0, {});
        const auto waist = make_piece(4, 4, 10, 0, {});
        const auto leggings = make_piece(5, 5, 10, 0, {});

        data_structures::armor_set penalised(helmet, plate, gauntlets, waist, leggings, 0, TORSO_INC_SKILL);
        penalised.finalize(all_skills, no_decorations);
        CHECK(negative_thresholds_of(penalised) == 2);

        // a set that reaches only a positive threshold counts none
        const auto healthy_plate = make_piece(6, 2, 10, 0, {{1, 20}});
        data_structures::armor_set healthy(helmet, healthy_plate, gauntlets, waist, leggings, 0, TORSO_INC_SKILL);
        healthy.finalize(all_skills, no_decorations);
        CHECK(negative_thresholds_of(healthy) == 1);

        // and one that reaches nothing at all counts none, before and after finalize
        data_structures::armor_set nothing = set_with_defence_points(0);
        CHECK(negative_thresholds_of(nothing) == 0);
        nothing.finalize(all_skills, no_decorations);
        CHECK(negative_thresholds_of(nothing) == 0);
    }

    void test_stat_altering_skills_reads_the_defence_bonus() {
        const search_logic::stat_altering_skills found(skills_with_defence());
        CHECK(found.get_torso_inc_skill_id() == TORSO_INC_SKILL);
        CHECK(found.get_defence_skill_id() == DEFENCE_SKILL);
        // the search needs the largest bonus as an upper bound for its cut
        CHECK(found.get_max_defence_bonus() == 40);

        // a database without the Defense skill would rank every set by its pieces alone, so it must not pass silently
        std::map<int, data_structures::skill_with_thresholds> without_defence;
        without_defence.emplace(TORSO_INC_SKILL, data_structures::skill_with_thresholds(TORSO_INC_SKILL, data_structures::skill_names::TORSO_INC));
        try {
            (void) search_logic::stat_altering_skills{without_defence};
            CHECK(false);
        }
        catch (const std::runtime_error&) {
            CHECK(true);
        }

        // the amount lives in the name, so a name it cannot read has to be an error and not a zero
        std::map<int, data_structures::skill_with_thresholds> unreadable;
        unreadable.emplace(TORSO_INC_SKILL, data_structures::skill_with_thresholds(TORSO_INC_SKILL, data_structures::skill_names::TORSO_INC));
        unreadable.emplace(DEFENCE_SKILL, data_structures::skill_with_thresholds(DEFENCE_SKILL, data_structures::skill_names::DEFENCE, {{DEFENCE_SKILL, 700, "Defense Up", 10}}));
        try {
            (void) search_logic::stat_altering_skills{unreadable};
            CHECK(false);
        }
        catch (const std::runtime_error&) {
            CHECK(true);
        }
    }

    void test_defence_effect_reads_where_the_thresholds_sit() {
        const search_logic::stat_altering_skills found(skills_with_defence());
        // the real data: nothing below ten points on either side
        CHECK(found.defence_effect_for_points(0) == 0);
        CHECK(found.defence_effect_for_points(9) == 0);
        CHECK(found.defence_effect_for_points(10) == 20);
        CHECK(found.defence_effect_for_points(-9) == 0);
        CHECK(found.defence_effect_for_points(-10) == -20);
        // more points never give less defence, which is what makes an upper bound of the points an upper bound of the defence
        CHECK(found.defence_effect_for_points(19) == 30);
        CHECK(found.defence_effect_for_points(1000) == 40);

        /**
         * The two sides may sit at different distances from zero, so one shortcut for both would be wrong.
         * Here the negative side starts at -5 and the positive one only at 10, and the effect has to follow
         * that and not some assumed distance.
         */
        std::map<int, data_structures::skill_with_thresholds> lopsided;
        lopsided.emplace(TORSO_INC_SKILL, data_structures::skill_with_thresholds(TORSO_INC_SKILL, data_structures::skill_names::TORSO_INC));
        lopsided.emplace(DEFENCE_SKILL, data_structures::skill_with_thresholds(DEFENCE_SKILL, data_structures::skill_names::DEFENCE, {
                                                                                  {DEFENCE_SKILL, 701, "Defense -15", -5},
                                                                                  {DEFENCE_SKILL, 702, "Defense +20", 10}
                                                                              }));
        add_resistance_skills(lopsided);
        const search_logic::stat_altering_skills uneven(lopsided);
        CHECK(uneven.defence_effect_for_points(-5) == -15);
        CHECK(uneven.defence_effect_for_points(-4) == 0);
        // seven points reach nothing, because the positive side starts at ten
        CHECK(uneven.defence_effect_for_points(7) == 0);
        CHECK(uneven.defence_effect_for_points(10) == 20);
    }

    void test_total_order_uses_the_final_defence() {
        const std::map<int, data_structures::skill_with_thresholds> all_skills = skills_with_defence();
        const std::map<int, data_structures::decoration> no_decorations;

        // more defence on the pieces, but the Defense skill takes 20 of it away during a quest
        data_structures::armor_set penalised = set_with_defence_points(-10);
        penalised.finalize(all_skills, no_decorations);
        // no penalty, and five defence less on the pieces
        const auto helmet = make_piece(11, 1, 5, 0, {});
        const auto plate = make_piece(12, 2, 10, 0, {});
        const auto gauntlets = make_piece(13, 3, 10, 0, {});
        const auto waist = make_piece(14, 4, 10, 0, {});
        const auto leggings = make_piece(15, 5, 10, 0, {});
        data_structures::armor_set clean(helmet, plate, gauntlets, waist, leggings, 0, TORSO_INC_SKILL);
        clean.finalize(all_skills, no_decorations);

        CHECK(penalised.get_sum_defence() == 50 && clean.get_sum_defence() == 45);
        CHECK(penalised.get_final_defence() == 30 && clean.get_final_defence() == 45);
        // the set with the higher piece sum has to be the worse solution, which is what it is in the game
        CHECK(penalised < clean);
        CHECK(!(clean < penalised));
    }

    void test_to_string_lists_are_alphabetical() {
        // the ids run against the alphabet on purpose, because the maps are keyed by id
        std::map<int, data_structures::decoration> jewels;
        jewels.emplace(1, data_structures::decoration(1, "Strongest Jewel", 3));
        jewels.emplace(2, data_structures::decoration(2, "attack jewel", 1));
        jewels.emplace(3, data_structures::decoration(3, "Fierce Jewel", 2));

        std::map<int, data_structures::skill_with_thresholds> all_skills = skills_with_defence();
        all_skills.emplace(1, data_structures::skill_with_thresholds(1, "Zeta", {{1, 100, "Zeta +1", 10}}));
        all_skills.emplace(2, data_structures::skill_with_thresholds(2, "Alpha", {{2, 200, "Alpha +1", 10}}));

        // skill 1 sorts last by name and first by id, skill 2 the other way around
        const auto helmet = make_piece(1, 1, 10, 0, {{1, 10}});
        const auto plate = make_piece(2, 2, 10, 0, {{2, 10}});
        const auto gauntlets = make_piece(3, 3, 10, 0, {});
        const auto waist = make_piece(4, 4, 10, 0, {});
        const auto leggings = make_piece(5, 5, 10, 0, {});

        data_structures::armor_set set(helmet, plate, gauntlets, waist, leggings, 0, TORSO_INC_SKILL);
        set.set_equipped_decorations({{1, 1}, {2, 2}, {3, 3}});
        set.finalize(all_skills, jewels);
        const std::string reported = set.to_string(jewels);

        // the case must not decide the order, so "attack jewel" still comes first
        CHECK(reported.find("2 attack jewel\n3 Fierce Jewel\n1 Strongest Jewel\n") != std::string::npos);
        CHECK(reported.find("Alpha +1\nZeta +1\n") != std::string::npos);

        // the same for the plate decorations of a set with torso inc
        const auto torso_gauntlets = make_piece(6, 3, 10, 0, {{TORSO_INC_SKILL, 1}});
        data_structures::armor_set torso_set(helmet, plate, torso_gauntlets, waist, leggings, 0, TORSO_INC_SKILL);
        torso_set.set_plate_decorations({{1, 1}, {3, 3}});
        torso_set.finalize(all_skills, jewels);
        CHECK(torso_set.to_string(jewels).find("3 Fierce Jewel\n1 Strongest Jewel\n") != std::string::npos);
    }

    void test_to_lower_ascii() {
        CHECK(util::string_tools::to_lower_ascii("Bullet Limit") == "bullet limit");
        CHECK(util::string_tools::to_lower_ascii("PierceS/PierceBow Up") == "pierces/piercebow up");
        CHECK(util::string_tools::to_lower_ascii("Sharpness -1") == "sharpness -1");
        CHECK(util::string_tools::to_lower_ascii("").empty());
    }

    // one group per given size, each of that many pieces without skills, the profile does not matter to the pool
    std::vector<search_logic::piece_group> make_groups(const int type_id, const std::vector<int>& sizes) {
        std::vector<search_logic::piece_group> groups;
        int id = type_id * 1000;
        for (const int size : sizes) {
            std::vector<std::shared_ptr<const data_structures::armor_piece>> members;
            for (int index = 0; index < size; index++) {
                members.push_back(make_piece(id++, type_id, 10, 0, {}));
            }
            groups.emplace_back(search_logic::piece_profile({}, 0, false, {}), std::move(members));
        }
        return groups;
    }

    std::vector<search_logic::piece_group> make_groups(const int type_id, const int count) {
        return make_groups(type_id, std::vector<int>(static_cast<size_t>(count), 1));
    }

    int first_id(const search_logic::piece_range& range) {
        return range.begin()->get_members().front()->get_id();
    }

    void test_work_units_cover_every_pair_once() {
        // the two slots with the most candidates make the units, here the plates and the leggings
        const search_logic::piece_pool pool(make_groups(1, 2), make_groups(2, 7), make_groups(3, 3), make_groups(4, 4), make_groups(5, 5));
        CHECK(pool.work_unit_count() == 7 * 5);
        CHECK(pool.search_space_size() == 2 * 7 * 3 * 4 * 5);

        // the diagonal walk has to stay a bijection, or a unit would be searched twice and another one never
        std::set<std::pair<int, int>> seen;
        bool every_unit_pins_two_slots = true;
        for (size_t index = 0; index < pool.work_unit_count(); index++) {
            const search_logic::work_unit unit = pool.unit_at(index);
            // the two outer slots hold one piece, the other three keep all their candidates
            every_unit_pins_two_slots &= unit.get_plates().size() == 1 && unit.get_leggings().size() == 1 && unit.get_helmets().size() == 2 && unit.get_gauntlets().size() == 3
                    && unit.get_waists().size() == 4;
            seen.emplace(first_id(unit.get_plates()), first_id(unit.get_leggings()));
        }
        CHECK(every_unit_pins_two_slots);
        CHECK(seen.size() == 7 * 5);

        // units that run at the same time must share neither pinned piece
        CHECK(first_id(pool.unit_at(0).get_plates()) != first_id(pool.unit_at(1).get_plates()));
        CHECK(first_id(pool.unit_at(0).get_leggings()) != first_id(pool.unit_at(1).get_leggings()));

        // the search space counts pieces, the units count groups
        const search_logic::piece_pool grouped(make_groups(1, {2, 1}), make_groups(2, {2}), make_groups(3, {1}), make_groups(4, {1}), make_groups(5, {2, 1, 1}));
        CHECK(grouped.search_space_size() == 24);
        CHECK(grouped.work_unit_count() == 3 * 2);
    }

    void test_solution_store_keeps_the_best_and_raises_the_cut() {
        search_logic::solution_store store(2);
        // nothing is cut while the store has room, whatever has been added so far
        CHECK(store.get_cut() == std::numeric_limits<int>::min());

        const auto weak = make_piece(1, 1, 10, 0, {});
        const auto strong = make_piece(2, 1, 50, 0, {});
        const auto rest = make_piece(3, 2, 0, 0, {});
        store.add(data_structures::armor_set(weak, rest, rest, rest, rest, 0, TORSO_INC_SKILL));
        CHECK(store.get_cut() == std::numeric_limits<int>::min());
        store.add(data_structures::armor_set(strong, rest, rest, rest, rest, 0, TORSO_INC_SKILL));
        // full now, so the cut is the worst kept set
        CHECK(store.get_cut() == 10);

        // a better set drops the worst one and the cut rises, which is what makes a stale read safe
        const auto stronger = make_piece(4, 1, 90, 0, {});
        store.add(data_structures::armor_set(stronger, rest, rest, rest, rest, 0, TORSO_INC_SKILL));
        CHECK(store.get_cut() == 50);
        // a worse set changes nothing
        store.add(data_structures::armor_set(weak, rest, rest, rest, rest, 0, TORSO_INC_SKILL));
        CHECK(store.get_cut() == 50);

        const std::vector<data_structures::armor_set> taken = store.take();
        CHECK(taken.size() == 2);
        CHECK(store.get_cut() == std::numeric_limits<int>::min());
    }

    // no database in the environment, so every case that is not about the database gets the default file
    std::optional<cli::options> parse(const std::vector<std::string>& arguments) {
        return cli::argument_parser::parse(arguments, "");
    }

    // the parser must throw for this argument list, whatever the rest of it says
    bool rejects(const std::vector<std::string>& arguments) {
        try {
            parse(arguments);
            return false;
        }
        catch (const cli::usage_error&) {
            return true;
        }
    }

    void test_argument_defaults() {
        const cli::options options = parse({"--desired-skill-thresholds=Guts"}).value();
        CHECK(options.get_desired_skill_thresholds() == std::vector<std::string>({"Guts"}));
        CHECK(options.get_request().get_hunter_class() == hunter_class::blademaster);
        CHECK(options.get_request().get_hunter_sex() == hunter_sex::male);
        // the default bounds keep every piece
        CHECK(options.get_exclusions().get_min_rarity() == 1);
        CHECK(options.get_exclusions().get_max_rarity() == 10);
        CHECK(options.get_request().get_weapon_decoration_slots() == 0);
        CHECK(!options.wants_extra_skills());
        CHECK(options.get_request().get_max_solutions() == 100);
        // the default has to leave the penalties alone, so an existing run keeps finding the same sets
        CHECK(options.get_request().get_max_negative_thresholds() == 1000);
        // zero means one worker per core, which is what a run without the option has to do
        CHECK(options.get_threads() == 0);
    }

    void test_argument_values() {
        const cli::options options = parse({
            "--desired-skill-thresholds=Guts,Abnormal Sts Atk Up,Focus,Bullet Limit",
            "--weapon-style=gunner", "--gender=female", "--min-rarity=3", "--max-rarity=8", "--weapon-decoration-slots=3", "--extra-skills=true", "--max-solutions=250",
            "--max-negative-thresholds=0"
        }).value();
        CHECK(options.get_desired_skill_thresholds() == std::vector<std::string>({"Guts", "Abnormal Sts Atk Up", "Focus", "Bullet Limit"}));
        CHECK(options.get_request().get_hunter_class() == hunter_class::gunner);
        CHECK(options.get_request().get_hunter_sex() == hunter_sex::female);
        CHECK(options.get_exclusions().get_min_rarity() == 3);
        CHECK(options.get_exclusions().get_max_rarity() == 8);
        // one bound may equal the other
        CHECK(parse({"--desired-skill-thresholds=Guts", "--min-rarity=7", "--max-rarity=7"}).value().get_exclusions().get_max_rarity() == 7);
        CHECK(options.get_request().get_weapon_decoration_slots() == 3);
        CHECK(options.wants_extra_skills());
        CHECK(options.get_request().get_max_solutions() == 250);
        // zero is a real value, it means no solution may carry a penalty
        CHECK(options.get_request().get_max_negative_thresholds() == 0);
        CHECK(parse({"--desired-skill-thresholds=Guts", "--max-negative-thresholds=2"}).value().get_request().get_max_negative_thresholds() == 2);

        // the other spelling of the two choices
        CHECK(parse({"--desired-skill-thresholds=Guts", "--weapon-style=blademaster"}).value().get_request().get_hunter_class() == hunter_class::blademaster);
        CHECK(parse({"--desired-skill-thresholds=Guts", "--gender=male"}).value().get_request().get_hunter_sex() == hunter_sex::male);
        // a bare flag means true
        CHECK(parse({"--desired-skill-thresholds=Guts", "--extra-skills"}).value().wants_extra_skills());
        CHECK(!parse({"--desired-skill-thresholds=Guts", "--extra-skills=false"}).value().wants_extra_skills());
        CHECK(parse({"--desired-skill-thresholds=Guts", "--threads=4"}).value().get_threads() == 4);
    }

    void test_threshold_list_splitting() {
        // spaces around an entry are noise, spaces inside a name are part of it
        const cli::options options = parse({"--desired-skill-thresholds= Guts , Bullet Limit "}).value();
        CHECK(options.get_desired_skill_thresholds() == std::vector<std::string>({"Guts", "Bullet Limit"}));
        // a name may hold a minus, a slash, brackets and an apostrophe
        CHECK(parse({"--desired-skill-thresholds=Sharpness -1,PierceS/PierceBow Up,Attack Up (Small)"}).value().get_desired_skill_thresholds().size() == 3);
        // duplicates are harmless, strictest_threshold_per_skill deals with them
        CHECK(parse({"--desired-skill-thresholds=Guts,Guts"}).value().get_desired_skill_thresholds().size() == 2);

        // an empty entry is a mistake, not an empty list
        CHECK(rejects({"--desired-skill-thresholds="}));
        CHECK(rejects({"--desired-skill-thresholds=Guts,"}));
        CHECK(rejects({"--desired-skill-thresholds=,Guts"}));
        CHECK(rejects({"--desired-skill-thresholds=Guts,,Focus"}));
        CHECK(rejects({"--desired-skill-thresholds= "}));
    }

    void test_number_with_space_or_plus_is_refused() {
        CHECK(rejects({"--desired-skill-thresholds=Guts", "--threads= 4"}));
        CHECK(rejects({"--desired-skill-thresholds=Guts", "--threads=+4"}));
        CHECK(parse({"--desired-skill-thresholds=Guts", "--threads=4"}).has_value());
    }

    void test_argument_errors() {
        // at least one threshold is required
        CHECK(rejects({}));
        CHECK(rejects({"--min-rarity=9"}));
        CHECK(rejects({"--desired-skill-thresholds"}));

        CHECK(rejects({"--desired-skill-thresholds=Guts", "--unknown-option=1"}));
        CHECK(rejects({"--desired-skill-thresholds=Guts", "Guts"}));
        CHECK(rejects({"--desired-skill-thresholds=Guts", "-x=1"}));
        // the same option twice would let the last one win without a word
        CHECK(rejects({"--desired-skill-thresholds=Guts", "--max-rarity=9", "--max-rarity=8"}));

        // only the two spellings are accepted
        CHECK(rejects({"--desired-skill-thresholds=Guts", "--weapon-style=Gunner"}));
        CHECK(rejects({"--desired-skill-thresholds=Guts", "--gender=other"}));
        CHECK(rejects({"--desired-skill-thresholds=Guts", "--extra-skills=yes"}));
        CHECK(rejects({"--desired-skill-thresholds=Guts", "--weapon-style"}));

        // numbers and their ranges
        CHECK(rejects({"--desired-skill-thresholds=Guts", "--min-rarity=0"}));
        CHECK(rejects({"--desired-skill-thresholds=Guts", "--max-rarity=11"}));
        CHECK(rejects({"--desired-skill-thresholds=Guts", "--min-rarity=8", "--max-rarity=3"}));
        // the game keeps no rank for a recipe, so the options are gone
        CHECK(rejects({"--desired-skill-thresholds=Guts", "--hunter-rank=9"}));
        CHECK(rejects({"--desired-skill-thresholds=Guts", "--elder-rank=9"}));
        CHECK(rejects({"--desired-skill-thresholds=Guts", "--weapon-decoration-slots=-1"}));
        CHECK(rejects({"--desired-skill-thresholds=Guts", "--weapon-decoration-slots=4"}));
        CHECK(rejects({"--desired-skill-thresholds=Guts", "--max-solutions=0"}));
        CHECK(rejects({"--desired-skill-thresholds=Guts", "--max-solutions=1000001"}));
        CHECK(rejects({"--desired-skill-thresholds=Guts", "--max-negative-thresholds=-1"}));
        CHECK(rejects({"--desired-skill-thresholds=Guts", "--max-negative-thresholds=1001"}));
        CHECK(rejects({"--desired-skill-thresholds=Guts", "--max-negative-thresholds"}));
        // a trailing character must not pass as a number
        CHECK(rejects({"--desired-skill-thresholds=Guts", "--max-rarity=9x"}));
        CHECK(rejects({"--desired-skill-thresholds=Guts", "--max-rarity="}));
    }

    void test_exclusion_arguments() {
        CHECK(parse({"--desired-skill-thresholds=Guts"}).value().get_exclusions().get_piece_names().empty());
        const cli::options options = parse({"--desired-skill-thresholds=Guts", "--excluded-pieces=Pirate J Skirt,Velociprey Helm S",
                                            "--excluded-decorations= Wall Jewel , Attack Jewel ", "--excluded-materials=Power Seed"}).value();
        CHECK(options.get_exclusions().get_piece_names() == std::vector<std::string>({"Pirate J Skirt", "Velociprey Helm S"}));
        // spaces around an entry are noise, spaces inside a name are part of it
        CHECK(options.get_exclusions().get_decoration_names() == std::vector<std::string>({"Wall Jewel", "Attack Jewel"}));
        CHECK(options.get_exclusions().get_material_names() == std::vector<std::string>({"Power Seed"}));
        // an empty entry is a mistake, and so is the same option twice
        CHECK(rejects({"--desired-skill-thresholds=Guts", "--excluded-pieces=A,,B"}));
        CHECK(rejects({"--desired-skill-thresholds=Guts", "--excluded-decorations="}));
        CHECK(rejects({"--desired-skill-thresholds=Guts", "--excluded-materials"}));
        CHECK(rejects({"--desired-skill-thresholds=Guts", "--excluded-materials=Power Seed", "--excluded-materials=Iron Ore"}));
    }

    // the message of the usage error, or nothing when the arguments are accepted
    std::string usage_message(const std::vector<std::string>& arguments) {
        try {
            (void) parse(arguments);
        }
        catch (const cli::usage_error& error) {
            return error.what();
        }
        return "";
    }

    void test_weapon_argument() {
        const cli::options options = parse({"--desired-skill-thresholds=Guts", "--weapon=Knockout Dragonsword"}).value();
        CHECK(options.get_weapon_name() == std::optional<std::string>("Knockout Dragonsword"));
        CHECK(!parse({"--desired-skill-thresholds=Guts"}).value().get_weapon_name().has_value());
    }

    void test_weapon_conflicts_with_style_and_slots() {
        const std::string conflict = "--weapon sets the weapon style and the decoration slots, leave out --weapon-style and --weapon-decoration-slots";
        CHECK(usage_message({"--desired-skill-thresholds=Guts", "--weapon=Hunter's Bow II", "--weapon-style=gunner"}) == conflict);
        CHECK(usage_message({"--desired-skill-thresholds=Guts", "--weapon-decoration-slots=0", "--weapon=Hunter's Bow II"}) == conflict);
    }

    void test_weapon_takes_one_name() {
        CHECK(usage_message({"--desired-skill-thresholds=Guts", "--weapon=Bone,Iron Katana"}) == "--weapon takes one name");
    }

    void test_empty_weapon_name() {
        CHECK(usage_message({"--desired-skill-thresholds=Guts", "--weapon="}) == "Empty name in --weapon");
        CHECK(usage_message({"--desired-skill-thresholds=Guts", "--weapon= "}) == "Empty name in --weapon");
    }

    void test_options_with_weapon() {
        const cli::options options = parse({"--desired-skill-thresholds=Guts", "--weapon=hunter's bow ii"}).value()
                                         .with_weapon(data_structures::weapon(300, "Hunter's Bow II", true, 1000, 0, data_structures::weapon_class::bow));
        CHECK(options.get_request().get_hunter_class() == hunter_class::gunner);
        CHECK(options.get_request().get_weapon_decoration_slots() == 0);
        CHECK(options.describe().find("gunner") != std::string::npos);
        CHECK(options.describe().find("weapon slots 0 (Hunter's Bow II)") != std::string::npos);
        const cli::options blade = parse({"--desired-skill-thresholds=Guts", "--weapon=iron impact"}).value()
                                       .with_weapon(data_structures::weapon(400, "Iron Impact", false, 1000, 3, data_structures::weapon_class::hammer));
        CHECK(blade.get_request().get_hunter_class() == hunter_class::blademaster);
        CHECK(blade.get_request().get_weapon_decoration_slots() == 3);
        CHECK(blade.describe().find("weapon slots 3 (Iron Impact)") != std::string::npos);
        const cli::options plain = parse({"--desired-skill-thresholds=Guts", "--weapon-decoration-slots=2"}).value();
        CHECK(plain.describe().find("weapon slots 2,") != std::string::npos);
    }

    void test_database_option() {
        // the options have to be held, a reference into the temporary optional would dangle
        const cli::options with_defaults = parse({"--desired-skill-thresholds=Guts"}).value();
        CHECK(with_defaults.get_database_file() == std::filesystem::path("setsmith.sqlite3"));
        // the environment wins over the default and the option over the environment
        CHECK(cli::argument_parser::parse({"--desired-skill-thresholds=Guts"}, "/x/env.sqlite3").value().get_database_file() == std::filesystem::path("/x/env.sqlite3"));
        CHECK(cli::argument_parser::parse({"--desired-skill-thresholds=Guts", "--db=/x/opt.sqlite3"}, "/x/env.sqlite3").value().get_database_file() ==
            std::filesystem::path("/x/opt.sqlite3"));
        // an empty value is a mistake, not a way to clear the default
        CHECK(rejects({"--desired-skill-thresholds=Guts", "--db="}));
        // the options of the old database server are gone
        CHECK(rejects({"--desired-skill-thresholds=Guts", "--password=word"}));
        CHECK(rejects({"--desired-skill-thresholds=Guts", "--url=localhost:3307"}));
        CHECK(rejects({"--desired-skill-thresholds=Guts", "--user=reader"}));
    }

    void test_help_asks_for_no_search() {
        // help wins over everything, even over the missing required option
        CHECK(!parse({"--help"}).has_value());
        CHECK(!parse({"-h"}).has_value());
        CHECK(!parse({"--desired-skill-thresholds=Guts", "--help"}).has_value());
        CHECK(!cli::argument_parser::usage_text().empty());
    }

    void test_database_location() {
        CHECK(common::database_location::default_file() == "setsmith.sqlite3");
        CHECK(common::database_location::variable() == "SETSMITH_DB");
        CHECK(common::database_location::resolve("", nullptr) == std::filesystem::path("setsmith.sqlite3"));
        CHECK(common::database_location::resolve("", "/x/env.sqlite3") == std::filesystem::path("/x/env.sqlite3"));
        CHECK(common::database_location::resolve("/x/opt.sqlite3", "/x/env.sqlite3") == std::filesystem::path("/x/opt.sqlite3"));
        // an empty variable is the same as none
        CHECK(common::database_location::resolve("", "") == std::filesystem::path("setsmith.sqlite3"));
    }

    void test_sqlite_round_trip() {
        const std::filesystem::path directory = fresh_directory("sqlite");
        const std::filesystem::path file = directory / "round trip.sqlite3";
        const std::filesystem::path missing = directory / "missing.sqlite3";

        common::sqlite_database created = common::sqlite_database::create_new(file);
        created.execute("CREATE TABLE T (ID INTEGER PRIMARY KEY, NAME TEXT COLLATE NOCASE); INSERT INTO T VALUES (1, 'Hunter''s Jewel'), (2, 'a\\b');");
        common::sqlite_statement query = created.prepare("select ID, NAME from T where NAME = ? order by ID");
        query.bind(1, "hunter's jewel");
        CHECK(query.step());
        CHECK(query.column_int(0) == 1);
        CHECK(query.column_text(1) == "Hunter's Jewel");
        CHECK(!query.step());

        common::sqlite_statement backslash = created.prepare("select ID from T where NAME = ?");
        backslash.bind(1, "a\\b");
        CHECK(backslash.step() && backslash.column_int(0) == 2);

        common::sqlite_statement by_number = created.prepare("select NAME from T where ID = ?");
        by_number.bind(1, 2);
        CHECK(by_number.step() && by_number.column_text(0) == "a\\b");

        CHECK(throws([&] { (void) common::sqlite_database::create_new(file); }));
        CHECK(throws([&] { (void) common::sqlite_database::open_read_only(missing); }));
        CHECK(!std::filesystem::exists(missing));
        CHECK(throws([&] { created.execute("select * from NO_SUCH_TABLE"); }));
        CHECK(throws([&] { (void) created.prepare("select * from NO_SUCH_TABLE"); }));

        // a read only database sees the rows and refuses to write
        common::sqlite_database reader = common::sqlite_database::open_read_only(file);
        common::sqlite_statement count = reader.prepare("select count(*) from T");
        CHECK(count.step() && count.column_int(0) == 2);
        CHECK(throws([&] { reader.execute("INSERT INTO T VALUES (3, 'c')"); }));
    }

    void test_blob_literal() {
        CHECK(model::value::blob(std::string("\x00\xff\x10", 3)).literal() == "X'00ff10'");
        CHECK(model::value::blob("").literal() == "X''");
    }

    void test_sql_literal_for_sqlite() {
        CHECK(util::string_tools::sql_literal("Hunter's Jewel") == "'Hunter''s Jewel'");
        // SQLite reads a backslash as itself
        CHECK(util::string_tools::sql_literal("a\\b") == "'a\\b'");
    }

    void test_fold_case() {
        CHECK(util::string_tools::fold_case("PierceS/PierceBow Up") == "pierces/piercebow up");
        CHECK(util::string_tools::fold_case("").empty());
        // Latin-1 and Latin Extended-A letters fold like ASCII ones
        CHECK(util::string_tools::fold_case("Br\xC3\xBCnhild") == util::string_tools::fold_case("BR\xC3\x9CNHILD"));
        CHECK(util::string_tools::fold_case("G\xC3\xA1" "e") == "g\xC3\xA1" "e");
        CHECK(util::string_tools::fold_case("\xC5\xBD" "ELEZNIK") == "\xC5\xBE" "eleznik");
        CHECK(util::string_tools::fold_case("\xC5\xB8") == "\xC3\xBF");
        // signs have no case
        CHECK(util::string_tools::fold_case("Para Duration[\xC3\x97" "2]") == "para duration[\xC3\x97" "2]");
        // bytes that are not UTF-8 pass unchanged
        CHECK(util::string_tools::fold_case("A\xC3") == "a\xC3");
    }

    void test_is_valid_utf8() {
        CHECK(util::string_tools::is_valid_utf8(""));
        CHECK(util::string_tools::is_valid_utf8("Para Duration[\xC3\x97" "2]"));
        CHECK(util::string_tools::is_valid_utf8("\xE2\x82\xAC"));
        CHECK(util::string_tools::is_valid_utf8("\xF0\x9F\x98\x80"));
        // truncated, a stray continuation byte, overlong, a surrogate and past U+10FFFF
        CHECK(!util::string_tools::is_valid_utf8("\xC3"));
        CHECK(!util::string_tools::is_valid_utf8("\x80"));
        CHECK(!util::string_tools::is_valid_utf8("\xC0\xAF"));
        CHECK(!util::string_tools::is_valid_utf8("\xE0\x80\xAF"));
        CHECK(!util::string_tools::is_valid_utf8("\xED\xA0\x80"));
        CHECK(!util::string_tools::is_valid_utf8("\xF4\x90\x80\x80"));
        CHECK(!util::string_tools::is_valid_utf8("\xFF"));
    }

    void test_search_request_names_its_limits() {
        const search_request request = search_request(threshold_group::all_of({"Attack Up (L)"}), hunter_class::gunner, hunter_sex::female)
                                           .with_weapon_decoration_slots(2)
                                           .with_max_solutions(7)
                                           .with_max_negative_thresholds(1);
        CHECK(request.get_hunter_class() == hunter_class::gunner);
        CHECK(request.get_hunter_sex() == hunter_sex::female);
        CHECK(request.get_weapon_decoration_slots() == 2 && request.get_max_solutions() == 7 && request.get_max_negative_thresholds() == 1);
        const search_request plain(threshold_group::all_of({"Attack Up (L)"}), hunter_class::blademaster, hunter_sex::male);
        CHECK(plain.get_weapon_decoration_slots() == 0 && plain.get_max_solutions() == search_request::DEFAULT_MAX_SOLUTIONS &&
              plain.get_max_negative_thresholds() == search_request::DEFAULT_MAX_NEGATIVE_THRESHOLDS);
    }

    void test_append_utf8_widths() {
        std::string out;
        util::string_tools::append_utf8(out, U'A');
        util::string_tools::append_utf8(out, U'\u00D7');
        util::string_tools::append_utf8(out, U'\u20AC');
        util::string_tools::append_utf8(out, U'\U0001F600');
        CHECK(out == "A\xC3\x97\xE2\x82\xAC\xF0\x9F\x98\x80");
    }

    void test_to_utf8_keeps_only_valid_text() {
        CHECK(bytes::to_utf8("Para \xC3\x97" "2") == "Para \xC3\x97" "2");
        // a surrogate, an overlong sequence and a code point past U+10FFFF are read as latin-1
        CHECK(bytes::to_utf8("\xED\xA0\x80") == "\xC3\xAD\xC2\xA0\xC2\x80");
        CHECK(bytes::to_utf8("\xE0\x80\x80") == "\xC3\xA0\xC2\x80\xC2\x80");
        CHECK(bytes::to_utf8("\xF4\x90\x80\x80") == "\xC3\xB4\xC2\x90\xC2\x80\xC2\x80");
        CHECK(bytes::to_utf8("caf\xE9") == "caf\xC3\xA9");
    }

    data_structures::armor_piece_record make_record(const int id, const int type_id, const int defence, const int slots, std::map<int, int> skills,
                                                    const bool blademaster = true, const bool male = true, const int rarity = 1) {
        return {make_piece(id, type_id, defence, slots, std::move(skills)), male, !male, blademaster, !blademaster, rarity};
    }

    bool armor_candidate(const data_structures::armor_piece_record& record) {
        return search_logic::is_armor_candidate(record, data_structures::armor_piece_type::HELMET, hunter_class::blademaster, hunter_sex::male);
    }

    void test_armor_candidate_rules() {
        // the skills and the slots of a piece do not matter, every piece of the right kind is a candidate
        CHECK(armor_candidate(make_record(1, 1, 10, 0, {{7, 0}})));
        CHECK(armor_candidate(make_record(1, 1, 10, 0, {{7, -1}})));
        CHECK(armor_candidate(make_record(1, 1, 10, 0, {})));
        CHECK(armor_candidate(make_record(1, 1, 10, 2, {{8, 5}})));
        // the wrong type, the wrong class or the wrong gender rejects it
        CHECK(!armor_candidate(make_record(1, 2, 10, 3, {{7, 1}})));
        CHECK(!armor_candidate(make_record(1, 1, 10, 3, {{7, 1}}, false)));
        CHECK(!armor_candidate(make_record(1, 1, 10, 3, {{7, 1}}, true, false)));
        CHECK(search_logic::is_armor_candidate(make_record(1, 1, 10, 3, {{7, 1}}, false, false), data_structures::armor_piece_type::HELMET, hunter_class::gunner,
                                               hunter_sex::female));
    }

    // a piece for one sex, for the other or for both
    void test_fits_sex() {
        const auto record = [](const bool male, const bool female) {
            return data_structures::armor_piece_record(make_piece(1, 1, 10, 0, {}), male, female, true, true, 1);
        };
        CHECK(search_logic::fits_sex(record(true, false), hunter_sex::male));
        CHECK(!search_logic::fits_sex(record(true, false), hunter_sex::female));
        CHECK(!search_logic::fits_sex(record(false, true), hunter_sex::male));
        CHECK(search_logic::fits_sex(record(false, true), hunter_sex::female));
        CHECK(search_logic::fits_sex(record(true, true), hunter_sex::male));
        CHECK(search_logic::fits_sex(record(true, true), hunter_sex::female));
    }

    void test_decoration_candidate_rules() {
        const auto record = [](std::map<int, int> skills) {
            return data_structures::decoration(1, "jewel", 1, std::move(skills));
        };
        const data_structures::skill_threshold plus7(7, 71, "Plus 7", 10);
        const data_structures::skill_threshold plus8(8, 81, "Plus 8", 10);
        const data_structures::skill_threshold minus8(8, 82, "Minus 8", -10);
        // a wanted skill at 0 points does not make a candidate, at 1 it does
        CHECK(!search_logic::is_decoration_candidate(record({{7, 0}}), {plus7}));
        CHECK(search_logic::is_decoration_candidate(record({{7, 1}, {8, -2}}), {plus7}));
        CHECK(!search_logic::is_decoration_candidate(record({{8, 1}}), {plus7}));
        // a negative threshold wants the points that bring it closer
        CHECK(search_logic::is_decoration_candidate(record({{7, 1}, {8, -2}}), {minus8}));
        CHECK(!search_logic::is_decoration_candidate(record({{8, 3}}), {minus8}));
        CHECK(!search_logic::is_decoration_candidate(record({{7, 1}, {8, -2}}), {plus8}));
    }

    // the most points one slot takes away per skill, decorations with only positive points give no entry
    void test_best_negative_points_per_slot() {
        std::map<int, data_structures::decoration> decorations;
        decorations.emplace(1, data_structures::decoration(1, "small", 1, {{7, 1}, {8, -1}}));
        decorations.emplace(2, data_structures::decoration(2, "medium", 2, {{9, 1}, {8, -3}}));
        decorations.emplace(3, data_structures::decoration(3, "large", 3, {{8, -2}}));
        decorations.emplace(4, data_structures::decoration(4, "positive", 1, {{10, 2}}));
        const std::map<int, double> per_slot = search_logic::best_negative_points_per_slot(decorations);
        CHECK((per_slot == std::map<int, double>{{8, 1.5}}));
    }

    data_structures::game_data make_game_data(std::vector<data_structures::armor_piece_record> pieces) {
        std::map<int, data_structures::skill_with_thresholds> skills;
        skills.emplace(2, data_structures::skill_with_thresholds(2, "Guts", {{2, 30, "Guts", 10}, {2, 5, "Guts -1", -10}}));
        skills.emplace(4, data_structures::skill_with_thresholds(4, "Focus", {{4, 12, "Focus", 10}, {4, 13, "Distraction", -10}}));
        skills.emplace(6, data_structures::skill_with_thresholds(6, "Defense", {{6, 20, "Defense +20", 10}, {6, 8, "Defense +30", 15}}));
        return {std::move(pieces), {}, std::move(skills)};
    }

    data_structures::recipe_book no_recipes() {
        return {{}, {}, {}};
    }

    void test_rarity_bounds_exclude_pieces() {
        std::vector<data_structures::decoration> decorations;
        decorations.emplace_back(data_structures::decoration(5, "jewel", 1, {{2, 1}}));
        const data_structures::game_data data(
            {make_record(1, 1, 10, 0, {}, true, true, 1), make_record(2, 1, 10, 0, {}, true, true, 5), make_record(3, 1, 10, 0, {}, true, true, 10)},
            decorations, make_game_data({}).get_skills());
        const auto ids = [](const data_structures::game_data& kept) {
            std::vector<int> out;
            for (const data_structures::armor_piece_record& record : kept.get_armor_pieces()) {
                out.push_back(record.get_piece()->get_id());
            }
            return out;
        };
        const data_structures::game_data only_five = search_logic::apply_exclusions(data, no_recipes(), data_structures::exclusions({}, {}, {}, 5, 5));
        CHECK(ids(only_five) == std::vector<int>({2}));
        // rarity is not a property of a decoration, so the bounds leave them alone
        CHECK(only_five.get_decorations().size() == 1);
        CHECK(ids(search_logic::apply_exclusions(data, no_recipes(), data_structures::exclusions())) == std::vector<int>({1, 2, 3}));
        CHECK(ids(search_logic::apply_exclusions(data, no_recipes(), data_structures::exclusions({}, {}, {}, 1, 9))) == std::vector<int>({1, 2}));
        CHECK(ids(search_logic::apply_exclusions(data, no_recipes(), data_structures::exclusions({}, {}, {}, 2, 10))) == std::vector<int>({2, 3}));
    }

    // real pieces, decorations and recipes of the game, the ids are the database ids
    data_structures::game_data named_game_data() {
        const auto record = [](const int id, const int type_id, const std::string& name) {
            return data_structures::armor_piece_record(std::make_shared<data_structures::armor_piece>(id, type_id, name, 10, 0, 0, 0, 0, 0, 0), true, true, true, true, 1);
        };
        std::vector<data_structures::decoration> decorations;
        decorations.emplace_back(data_structures::decoration(42, "Attack Jewel", 1));
        decorations.emplace_back(data_structures::decoration(118, "Wall Jewel", 2));
        return {{record(135, 1, "Velociprey Helm S"), record(1543, 4, "Pirate J Skirt"), record(434, 1, "Comrade Piercing"), record(433, 1, "Ambitious Piercing")},
                std::move(decorations), make_game_data({}).get_skills()};
    }

    data_structures::recipe_book named_recipes() {
        return {{{904, "Commendation G"}, {319, "Felyne Fur Ruby"}, {256, "Emperor Cricket"}, {917, "FlynMealPassPlus"}, {918, "Comrade Ticket"}, {944, "Suiko Jewel"},
                 {186, "Power Seed"}, {382, "Kut-Ku Scale"}, {350, "Velociprey Scle+"}, {352, "Velociprey Hide+"}, {206, "Carbalite Ore"}},
                {{434, {{904, 319, 256, 917}, {918}}}, {135, {{350, 352, 206}}}},
                {{42, {{944, 186, 382}}}}};
    }

    std::vector<std::string> kept_names(const data_structures::game_data& kept) {
        std::vector<std::string> names;
        for (const data_structures::armor_piece_record& record : kept.get_armor_pieces()) {
            names.push_back(record.get_piece()->get_name());
        }
        for (const data_structures::decoration& jewel : kept.get_decorations()) {
            names.push_back(jewel.get_name());
        }
        return names;
    }

    data_structures::exclusions excluding(std::vector<std::string> pieces, std::vector<std::string> decorations, std::vector<std::string> materials) {
        return {std::move(pieces), std::move(decorations), std::move(materials), data_structures::exclusions::LOWEST_RARITY, data_structures::exclusions::HIGHEST_RARITY};
    }

    void test_exclusions_by_name() {
        const data_structures::game_data data = named_game_data();
        // names are compared without regard to case, as the thresholds are
        CHECK(kept_names(search_logic::apply_exclusions(data, named_recipes(), excluding({"pirate j skirt", "VELOCIPREY HELM S"}, {}, {})))
              == std::vector<std::string>({"Comrade Piercing", "Ambitious Piercing", "Attack Jewel", "Wall Jewel"}));
        CHECK(kept_names(search_logic::apply_exclusions(data, named_recipes(), excluding({}, {"wall JEWEL"}, {})))
              == std::vector<std::string>({"Velociprey Helm S", "Pirate J Skirt", "Comrade Piercing", "Ambitious Piercing", "Attack Jewel"}));
        // skills are never excluded
        CHECK(search_logic::apply_exclusions(data, named_recipes(), excluding({"Pirate J Skirt"}, {"Wall Jewel"}, {"Power Seed"})).get_skills().size() == data.get_skills().size());
    }

    void test_material_exclusion_needs_every_recipe() {
        const data_structures::game_data data = named_game_data();
        // Comrade Piercing is also made from a Comrade Ticket alone
        CHECK(kept_names(search_logic::apply_exclusions(data, named_recipes(), excluding({}, {}, {"Commendation G"})))
              == std::vector<std::string>({"Velociprey Helm S", "Pirate J Skirt", "Comrade Piercing", "Ambitious Piercing", "Attack Jewel", "Wall Jewel"}));
        CHECK(kept_names(search_logic::apply_exclusions(data, named_recipes(), excluding({}, {}, {"commendation g", "Comrade Ticket"})))
              == std::vector<std::string>({"Velociprey Helm S", "Pirate J Skirt", "Ambitious Piercing", "Attack Jewel", "Wall Jewel"}));
        // the only recipe of Attack Jewel needs a Power Seed
        CHECK(kept_names(search_logic::apply_exclusions(data, named_recipes(), excluding({}, {}, {"Power Seed"})))
              == std::vector<std::string>({"Velociprey Helm S", "Pirate J Skirt", "Comrade Piercing", "Ambitious Piercing", "Wall Jewel"}));
    }

    void test_piece_without_recipe_stays() {
        const data_structures::game_data data = named_game_data();
        // Ambitious Piercing, Pirate J Skirt and Wall Jewel have no recipe in this book
        CHECK(kept_names(search_logic::apply_exclusions(data, named_recipes(),
                                                        excluding({}, {}, {"Commendation G", "Felyne Fur Ruby", "Emperor Cricket", "FlynMealPassPlus", "Comrade Ticket", "Suiko Jewel",
                                                                           "Power Seed", "Kut-Ku Scale", "Velociprey Scle+"})))
              == std::vector<std::string>({"Pirate J Skirt", "Ambitious Piercing", "Wall Jewel"}));
    }

    void test_unknown_exclusion_names() {
        const data_structures::game_data data = named_game_data();
        CHECK(data.unknown_piece_names({"pirate j skirt", "Pirate J Shirt", "VELOCIPREY HELM S", "Nonexistent"}) == std::vector<std::string>({"Pirate J Shirt", "Nonexistent"}));
        CHECK(data.unknown_decoration_names({"Wall Jewel", "Wal Jewel", "attack jewel"}) == std::vector<std::string>({"Wal Jewel"}));
        CHECK(named_recipes().unknown_item_names({"Iron Oar", "power seed", "Comrade Tiket"}) == std::vector<std::string>({"Iron Oar", "Comrade Tiket"}));
        CHECK(named_recipes().item_ids_of_names({"power seed", "Comrade Ticket"}) == std::set<int>({186, 918}));
    }

    void test_armor_candidates_order() {
        // defence 60, 52, then two at 50 with ids 9 and 3: order is 60, 52, then id 3, then id 9, a plate is left out
        const data_structures::game_data data = make_game_data({
            make_record(9, 1, 50, 3, {}), make_record(3, 1, 50, 3, {}), make_record(5, 1, 52, 3, {}), make_record(4, 1, 60, 1, {}), make_record(6, 2, 70, 3, {}),
        });
        const auto candidates = search_logic::armor_candidates(data, data_structures::armor_piece_type::HELMET, hunter_class::blademaster, hunter_sex::male);
        CHECK(candidates.size() == 4);
        CHECK(candidates.size() == 4 && candidates.at(0)->get_id() == 4 && candidates.at(1)->get_id() == 5 && candidates.at(2)->get_id() == 3 && candidates.at(3)->get_id() == 9);
    }

    void test_game_data_names() {
        const data_structures::game_data data = make_game_data({});
        CHECK(data.unknown_threshold_names({"guts", "Nonsense", "Focus"}) == std::vector<std::string>{"Nonsense"});
        CHECK(data.unknown_threshold_names({"GUTS -1", "defense +20"}).empty());
        // thresholds_of_names finds "Guts" by "guts"
        const std::vector<data_structures::skill_threshold> found = data.thresholds_of_names({"guts", "Distraction"});
        CHECK(found.size() == 2);
        CHECK(found.size() == 2 && found.at(0).get_threshold_id() == 13 && found.at(1).get_threshold_id() == 30);
        // positive_thresholds_except skips the given names and every threshold with value <= 0, ordered by threshold id
        CHECK(data.positive_thresholds_except({"FOCUS"}) == (std::vector<std::string>{"Defense +30", "Defense +20", "Guts"}));
        // extra_candidates also skips thresholds of a chosen skill whose value is not above the chosen one
        const std::vector<std::string> above_30 = data.extra_candidates({"Defense +30"});
        CHECK(std::ranges::find(above_30, std::string("Defense +30")) == above_30.end());
        CHECK(std::ranges::find(above_30, std::string("Defense +20")) == above_30.end());
        const std::vector<std::string> above_20 = data.extra_candidates({"Defense +20"});
        CHECK(std::ranges::find(above_20, std::string("Defense +30")) != above_20.end());
        CHECK(std::ranges::find(above_20, std::string("Defense +20")) == above_20.end());
        CHECK(data.extra_candidates({"defense +20"}) == above_20);
        CHECK(data.extra_candidates({}) == data.positive_thresholds_except({}));
        // a chosen negative threshold leaves out every positive one of its skill, a set cannot reach both
        const std::vector<std::string> beside_guts_minus = data.extra_candidates({"Guts -1"});
        CHECK(std::ranges::find(beside_guts_minus, std::string("Guts")) == beside_guts_minus.end());
        CHECK(std::ranges::find(beside_guts_minus, std::string("Focus")) != beside_guts_minus.end());
        // a threshold of a group is asked for already, so neither it nor a lower one of its skill is extra
        const std::vector<std::string> beside_a_group = data.extra_candidates({"Focus"}, {"defense +30"});
        CHECK(std::ranges::find(beside_a_group, std::string("Defense +30")) == beside_a_group.end());
        CHECK(std::ranges::find(beside_a_group, std::string("Defense +20")) == beside_a_group.end());
        CHECK(std::ranges::find(beside_a_group, std::string("Focus")) == beside_a_group.end());
        const std::vector<std::string> beside_the_lower = data.extra_candidates({}, {"Defense +20"});
        CHECK(std::ranges::find(beside_the_lower, std::string("Defense +20")) == beside_the_lower.end());
        CHECK(std::ranges::find(beside_the_lower, std::string("Defense +30")) != beside_the_lower.end());
        // a negative one of a group rules out nothing, other members of the group may hold instead
        const std::vector<std::string> beside_a_minus = data.extra_candidates({}, {"Guts -1"});
        CHECK(std::ranges::find(beside_a_minus, std::string("Guts")) != beside_a_minus.end());
    }

    // both signs of one skill cannot be reached at once, the names are the skills', ordered by skill id
    void test_conflicting_threshold_names() {
        const data_structures::game_data data = make_game_data({});
        CHECK(data.conflicting_threshold_names({"Guts", "Guts -1"}) == std::vector<std::string>{"Guts"});
        CHECK(data.conflicting_threshold_names({"GUTS -1", "guts"}) == std::vector<std::string>{"Guts"});
        CHECK(data.conflicting_threshold_names({"Distraction", "Guts -1", "Focus", "Guts"}) == (std::vector<std::string>{"Guts", "Focus"}));
        CHECK(data.conflicting_threshold_names({"Guts", "Focus"}).empty());
        CHECK(data.conflicting_threshold_names({"Defense +20", "Defense +30"}).empty());
        CHECK(data.conflicting_threshold_names({"Guts", "Distraction", "Nonsense"}).empty());
    }

    std::vector<int> member_ids(const search_logic::piece_group& group) {
        std::vector<int> ids;
        for (const auto& member : group.get_members()) {
            ids.push_back(member->get_id());
        }
        return ids;
    }

    // pieces with the same points of the desired skills, slots, Torso Inc and ranking points share a group
    void test_group_by_profile() {
        const data_structures::game_data data = make_game_data({});
        const std::vector<data_structures::skill_threshold> desired = data.thresholds_of_names({"Guts"});
        // ordered as armor_candidates orders them, by defence from the highest
        const std::vector<std::shared_ptr<const data_structures::armor_piece>> candidates = {
            make_piece(1, 1, 60, 2, {{2, 3}, {9, -2}}), make_piece(3, 1, 58, 1, {{2, 3}}), make_piece(2, 1, 55, 2, {{2, 3}}), make_piece(5, 1, 52, 0, {{1, 1}}),
            make_piece(4, 1, 50, 2, {{2, -1}}),
        };
        const std::vector<search_logic::piece_group> groups = search_logic::group_by_profile(candidates, desired, 1, {});
        CHECK(groups.size() == 4);
        if (groups.size() == 4) {
            // skill 9 is not part of the profile
            CHECK(member_ids(groups.at(0)) == (std::vector<int>{1, 2}));
            CHECK(groups.at(0).get_best_defence() == 60);
            CHECK(member_ids(groups.at(1)) == (std::vector<int>{3}));
            CHECK(member_ids(groups.at(2)) == (std::vector<int>{5}));
            // a negative point is a profile of its own
            CHECK(member_ids(groups.at(3)) == (std::vector<int>{4}));
        }
        const search_logic::piece_profile torso = search_logic::profile_of(*candidates.at(3), desired, 1, {});
        CHECK(torso.has_torso_inc());
        CHECK(torso.get_wanted_points() == std::vector<int>{0});
        CHECK(search_logic::profile_of(*candidates.at(0), desired, 1, {}).get_decoration_slots() == 2);

        // points of a ranking skill make a profile of their own
        std::vector<std::shared_ptr<const data_structures::armor_piece>> with_defense = candidates;
        with_defense.insert(with_defense.begin() + 3, make_piece(6, 1, 54, 2, {{2, 3}, {6, 3}}));
        const std::vector<search_logic::piece_group> ranked = search_logic::group_by_profile(with_defense, desired, 1, {6});
        CHECK(ranked.size() == 5);
        CHECK(ranked.size() == 5 && member_ids(ranked.at(0)) == (std::vector<int>{1, 2}) && member_ids(ranked.at(2)) == (std::vector<int>{6}));
        CHECK(search_logic::profile_of(*with_defense.at(3), desired, 1, {6}).get_ranking_points() == std::vector<int>{3});
        const std::vector<search_logic::piece_group> unranked = search_logic::group_by_profile(with_defense, desired, 1, {});
        CHECK(unranked.size() == 4 && member_ids(unranked.at(0)) == (std::vector<int>{1, 2, 6}));
    }

    void test_piece_group_rejects_empty() {
        const search_logic::piece_profile profile({0}, 0, false, {});
        CHECK(throws([&] { search_logic::piece_group(profile, {}); }));
    }

    // a small game with every kind of piece a real one has, Torso Inc only on non-plates and as the only skill
    const std::array<int, 4> FILLER_SKILLS = {3, 5, 7, 9};

    data_structures::game_data make_random_game_data(std::mt19937& random) {
        std::map<int, data_structures::skill_with_thresholds> skills;
        skills.emplace(1, data_structures::skill_with_thresholds(1, data_structures::skill_names::TORSO_INC));
        skills.emplace(2, data_structures::skill_with_thresholds(2, "Guts", {{2, 21, "Guts", 10}, {2, 22, "Guts -1", -10}}));
        // every piece carries ten points of one of these, between the wanted skills, so the rule of six can push a wanted skill out
        for (const int filler : FILLER_SKILLS) {
            const std::string name = "Filler " + std::to_string(filler);
            skills.emplace(filler, data_structures::skill_with_thresholds(filler, name, {{filler, filler * 10 + 1, name + " +1", 10}}));
        }
        skills.emplace(4, data_structures::skill_with_thresholds(4, "Focus", {{4, 41, "Focus", 10}, {4, 42, "Distraction", -10}}));
        skills.emplace(6, data_structures::skill_with_thresholds(6, data_structures::skill_names::DEFENCE,
                                                                 {{6, 61, "Defense -20", -10}, {6, 62, "Defense +20", 10}, {6, 63, "Defense +30", 15}, {6, 64, "Defense +40", 20}}));
        skills.emplace(8, data_structures::skill_with_thresholds(8, "Attack", {{8, 81, "Attack Up (Small)", 10}, {8, 82, "Attack Up (Large)", 20}, {8, 83, "Attack Down (Small)", -10}}));
        skills.emplace(10, data_structures::skill_with_thresholds(10, "Recoil", {{10, 101, "Recoil Reduction +1", 10}}));
        // no piece or decoration carries these two, they only fill the six slots in the tests of finalize
        skills.emplace(12, data_structures::skill_with_thresholds(12, "Sharpness", {{12, 121, "Sharpness +1", 10}}));
        skills.emplace(14, data_structures::skill_with_thresholds(14, "Evasion", {{14, 141, "Evasion +1", 10}}));
        add_resistance_skills(skills);

        // one decoration of every size for the skills that have them, the small one costs a point of another skill
        std::vector<data_structures::decoration> decorations;
        const std::array<int, 4> decorated_skills = {2, 4, 8, 6};
        int decoration_id = 1;
        for (size_t index = 0; index < decorated_skills.size(); index++) {
            const int skill = decorated_skills.at(index);
            const int other = decorated_skills.at((index + 1) % decorated_skills.size());
            decorations.emplace_back(data_structures::decoration(decoration_id, "jewel " + std::to_string(decoration_id), 1, {{skill, 1}, {other, -1}}));
            decoration_id++;
            decorations.emplace_back(data_structures::decoration(decoration_id, "jewel " + std::to_string(decoration_id), 2, {{skill, 3}}));
            decoration_id++;
            decorations.emplace_back(data_structures::decoration(decoration_id, "jewel " + std::to_string(decoration_id), 3, {{skill, 5}}));
            decoration_id++;
        }

        std::vector<data_structures::armor_piece_record> pieces;
        for (int type_id = 1; type_id <= 5; type_id++) {
            for (int index = 0; index < 5; index++) {
                const int defence = 20 + static_cast<int>(random() % 41);
                const int slots = static_cast<int>(random() % 3);
                std::map<int, int> piece_skills;
                if (type_id != 2 && random() % 6 == 0) {
                    piece_skills.emplace(1, 1);
                }
                else {
                    std::vector<int> pool = {2, 4, 6, 8, 10};
                    std::shuffle(pool.begin(), pool.end(), random);
                    const size_t count = random() % 4;
                    for (size_t skill_index = 0; skill_index < count; skill_index++) {
                        piece_skills.emplace(pool.at(skill_index), static_cast<int>(random() % 9) - 3);
                    }
                }
                piece_skills.emplace(FILLER_SKILLS.at(static_cast<size_t>(type_id + index) % FILLER_SKILLS.size()), 10);
                pieces.push_back(make_record(type_id * 100 + index, type_id, defence, slots, std::move(piece_skills)));
            }
        }
        return {std::move(pieces), std::move(decorations), std::move(skills)};
    }

    // the condition trees of the tests, the names are those of make_random_game_data
    std::vector<search_logic::threshold_group> test_trees() {
        using search_logic::threshold_group;
        return {
            {{"Guts"}, {threshold_group({"Focus", "Attack Up (Small)"}, {}, 1)}, std::nullopt},
            {{}, {threshold_group({"Attack Up (Large)"}, {threshold_group::all_of({"Guts", "Focus"})}, 1)}, std::nullopt},
            {{"Attack Up (Small)"}, {threshold_group({"Attack Up (Large)", "Recoil Reduction +1"}, {}, 1)}, std::nullopt},
            {{}, {threshold_group({"Guts", "Focus", "Attack Up (Small)"}, {}, 2)}, std::nullopt},
            {{"Distraction"}, {threshold_group({"Guts", "Attack Up (Small)"}, {}, 1)}, std::nullopt},
            {{"Defense +20"}, {threshold_group({"Guts"}, {threshold_group({"Focus"}, {threshold_group({"Attack Up (Small)", "Recoil Reduction +1"}, {}, 1)}, std::nullopt)}, 1)},
             std::nullopt},
        };
    }

    // four pieces with the given points and empty leggings, no slots, Torso Inc is skill 1 as in make_random_game_data
    data_structures::armor_set set_of_points(std::map<int, int> helmet, std::map<int, int> plate, std::map<int, int> gauntlets, std::map<int, int> waist) {
        return data_structures::armor_set(make_piece(1, 1, 10, 0, std::move(helmet)), make_piece(2, 2, 10, 0, std::move(plate)), make_piece(3, 3, 10, 0, std::move(gauntlets)),
                                          make_piece(4, 4, 10, 0, std::move(waist)), make_piece(5, 5, 10, 0, {}), 0, 1);
    }

    std::vector<int> reached_threshold_ids(const data_structures::armor_set& set) {
        std::vector<int> ids;
        for (const data_structures::skill_threshold& threshold : set.get_reached_thresholds()) {
            ids.push_back(threshold.get_threshold_id());
        }
        return ids;
    }

    // the game fills six slots, tree by tree in the order of the skill ids, and the seventh skill does nothing
    void test_finalize_activates_six_skills() {
        std::mt19937 random(1);
        const data_structures::game_data data = make_random_game_data(random);
        const std::map<int, data_structures::decoration> no_decorations;
        data_structures::armor_set set = set_of_points({{2, 10}, {4, 10}}, {{6, 10}, {8, 10}}, {{10, 10}, {12, 10}}, {{14, 10}});
        set.finalize(data.get_skills(), no_decorations);
        CHECK(data_structures::armor_set::max_active_skills == 6);
        CHECK(reached_threshold_ids(set) == (std::vector<int>{21, 41, 62, 81, 101, 121}));
        CHECK(set.to_string(no_decorations).find("Evasion +1") == std::string::npos);
    }

    // a tree with ten points and no threshold on that side takes a slot all the same
    void test_finalize_counts_an_empty_slot() {
        std::mt19937 random(1);
        const data_structures::game_data data = make_random_game_data(random);
        const std::map<int, data_structures::decoration> no_decorations;
        data_structures::armor_set set = set_of_points({{2, 10}, {4, 10}}, {{6, 10}, {8, 10}}, {{10, -10}, {12, 10}}, {{14, 10}});
        set.finalize(data.get_skills(), no_decorations);
        CHECK(reached_threshold_ids(set) == (std::vector<int>{21, 41, 62, 81, 121}));
        // nine points of Recoil take no slot, so Evasion is the sixth
        data_structures::armor_set nine = set_of_points({{2, 10}, {4, 10}}, {{6, 10}, {8, 10}}, {{10, -9}, {12, 10}}, {{14, 10}});
        nine.finalize(data.get_skills(), no_decorations);
        CHECK(reached_threshold_ids(nine) == (std::vector<int>{21, 41, 62, 81, 121, 141}));
    }

    // Defense is skill 7 here, behind six skills that all reach a threshold
    void test_inactive_defense_gives_no_defence() {
        std::map<int, data_structures::skill_with_thresholds> all_skills = skills_with_defence();
        for (int skill = 1; skill <= 6; skill++) {
            const std::string name = "Skill " + std::to_string(skill);
            all_skills.emplace(skill, data_structures::skill_with_thresholds(skill, name, {{skill, skill * 10, name + " -1", -10}, {skill, skill * 10 + 1, name + " +1", 10}}));
        }
        const std::map<int, data_structures::decoration> no_decorations;
        const auto six_before = [](const int defence_points) {
            return data_structures::armor_set(make_piece(1, 1, 10, 0, {{1, 10}, {2, 10}}), make_piece(2, 2, 10, 0, {{3, 10}, {4, 10}}), make_piece(3, 3, 10, 0, {{5, 10}, {6, 10}}),
                                              make_piece(4, 4, 10, 0, {{DEFENCE_SKILL, defence_points}}), make_piece(5, 5, 10, 0, {}), 0, TORSO_INC_SKILL);
        };
        data_structures::armor_set boosted = six_before(10);
        boosted.finalize(all_skills, no_decorations);
        CHECK(boosted.get_defence_from_skills() == 0);
        CHECK(boosted.get_final_defence() == 50);
        data_structures::armor_set penalised = six_before(-10);
        penalised.finalize(all_skills, no_decorations);
        CHECK(penalised.get_defence_from_skills() == 0);
        CHECK(negative_thresholds_of(penalised) == 0);
        // with one skill less in front, Defense is the sixth and counts
        data_structures::armor_set five_before(make_piece(1, 1, 10, 0, {{1, 10}, {2, 10}}), make_piece(2, 2, 10, 0, {{3, 10}, {4, 10}}), make_piece(3, 3, 10, 0, {{5, 10}}),
                                               make_piece(4, 4, 10, 0, {{DEFENCE_SKILL, -10}}), make_piece(5, 5, 10, 0, {}), 0, TORSO_INC_SKILL);
        five_before.finalize(all_skills, no_decorations);
        CHECK(five_before.get_defence_from_skills() == -20);
        CHECK(negative_thresholds_of(five_before) == 1);
    }

    // the condition of a search without groups for these thresholds
    search_logic::condition_branches flat(const data_structures::game_data& data, const std::vector<data_structures::skill_threshold>& thresholds) {
        std::vector<std::string> names;
        for (const data_structures::skill_threshold& threshold : thresholds) {
            names.push_back(threshold.get_name());
        }
        return search_logic::condition_branches::of(search_logic::threshold_group::all_of(names), data);
    }

    std::vector<int> ids_of(const std::vector<data_structures::skill_threshold>& thresholds) {
        std::vector<int> ids;
        for (const data_structures::skill_threshold& threshold : thresholds) {
            ids.push_back(threshold.get_threshold_id());
        }
        return ids;
    }

    // the threshold ids of one branch, in the order of the branch
    std::vector<int> branch_ids(const search_logic::condition_branches& condition, const size_t branch) {
        std::vector<int> ids;
        for (const size_t index : condition.get_branches().at(branch)) {
            ids.push_back(condition.get_thresholds().at(index).get_threshold_id());
        }
        return ids;
    }

    void test_flat_condition_is_one_branch() {
        std::mt19937 random(1);
        const data_structures::game_data data = make_random_game_data(random);
        const std::vector<std::string> names = {"Attack Up (Small)", "Guts", "Attack Up (Large)"};
        const auto condition = search_logic::condition_branches::of(search_logic::threshold_group::all_of(names), data);
        CHECK(condition.get_branches().size() == 1);
        CHECK(ids_of(condition.get_thresholds()) == ids_of(search_logic::strictest_threshold_per_skill(data.thresholds_of_names(names))));
        CHECK(branch_ids(condition, 0) == ids_of(condition.get_thresholds()));
    }

    void test_branches_of_groups() {
        using search_logic::threshold_group;
        std::mt19937 random(1);
        const data_structures::game_data data = make_random_game_data(random);
        const auto of = [&](const threshold_group& root) {
            return search_logic::condition_branches::of(root, data);
        };
        const auto one = of({{"Guts"}, {threshold_group({"Focus", "Recoil Reduction +1"}, {}, 1)}, std::nullopt});
        CHECK(one.get_branches().size() == 2);
        CHECK(branch_ids(one, 0) == (std::vector<int>{21, 41}));
        CHECK(branch_ids(one, 1) == (std::vector<int>{21, 101}));
        CHECK(of({{}, {threshold_group({"Guts", "Focus", "Attack Up (Small)"}, {}, 2)}, std::nullopt}).get_branches().size() == 3);
        const auto nested = of({{}, {threshold_group({"Attack Up (Small)"}, {threshold_group::all_of({"Focus", "Recoil Reduction +1"})}, 1)}, std::nullopt});
        CHECK(nested.get_branches().size() == 2);
        CHECK(branch_ids(nested, 0) == (std::vector<int>{81}));
        CHECK(branch_ids(nested, 1) == (std::vector<int>{41, 101}));
        // the stricter threshold of a skill stands for both in a branch
        const auto same = of({{"Attack Up (Small)"}, {threshold_group({"Attack Up (Large)", "Guts"}, {}, 1)}, std::nullopt});
        CHECK(same.get_branches().size() == 2);
        CHECK(branch_ids(same, 0) == (std::vector<int>{82}));
        CHECK(branch_ids(same, 1) == (std::vector<int>{21, 81}));
        // a branch that asks for everything another asks for is left out
        const auto minimal = of({{}, {threshold_group({"Guts"}, {threshold_group::all_of({"Guts", "Focus"})}, 1)}, std::nullopt});
        CHECK(minimal.get_branches().size() == 1);
        CHECK(branch_ids(minimal, 0) == (std::vector<int>{21}));
    }

    void test_invalid_trees_throw() {
        using search_logic::threshold_group;
        std::mt19937 random(1);
        const data_structures::game_data data = make_random_game_data(random);
        const auto rejects = [&](const threshold_group& root) {
            return throws([&] { (void) search_logic::condition_branches::of(root, data); });
        };
        CHECK(rejects({{"Guts"}, {threshold_group({}, {}, std::nullopt)}, std::nullopt}));
        CHECK(rejects({{"Guts"}, {threshold_group({"Focus"}, {}, 0)}, std::nullopt}));
        CHECK(rejects({{"Guts"}, {threshold_group({"Focus"}, {}, 2)}, std::nullopt}));
        CHECK(rejects({{"Guts"}, {threshold_group({"Distraction", "Attack Up (Small)"}, {}, 1)}, std::nullopt}));
        CHECK(rejects({{"Guts -1"}, {threshold_group({"Guts", "Focus"}, {}, 1)}, std::nullopt}));
        CHECK(!rejects({{"Guts -1"}, {threshold_group({"Focus", "Attack Up (Small)"}, {}, 1)}, std::nullopt}));
        // a negative threshold holds in every branch, so the root that asks for some of its children takes none
        CHECK(rejects({{"Guts -1", "Focus"}, {}, 1}));
        CHECK(rejects({{"Guts -1"}, {threshold_group({"Focus", "Attack Up (Small)"}, {}, 1)}, 2}));
        CHECK(!rejects({{"Guts", "Focus"}, {}, 1}));
    }

    void test_is_met_and_fits() {
        using search_logic::threshold_group;
        std::mt19937 random(1);
        const data_structures::game_data data = make_random_game_data(random);
        const auto one = search_logic::condition_branches::of({{"Guts"}, {threshold_group({"Focus", "Recoil Reduction +1"}, {}, 1)}, std::nullopt}, data);
        CHECK(ids_of(one.get_thresholds()) == (std::vector<int>{21, 41, 101}));
        CHECK(one.is_met({10, 10, 0}));
        CHECK(one.is_met({10, 0, 10}));
        CHECK(!one.is_met({10, 9, 9}));
        CHECK(!one.is_met({9, 10, 10}));
        const std::vector<double> one_short = {0, 3, 1};
        const std::vector<double> both_short = {0, 3, 2};
        CHECK(one.fits([&](const size_t index) { return one_short.at(index); }, 1));
        CHECK(!one.fits([&](const size_t index) { return both_short.at(index); }, 1));
    }

    void test_tree_accepts_through_an_active_branch() {
        using search_logic::threshold_group;
        std::mt19937 random(1);
        const data_structures::game_data data = make_random_game_data(random);
        const std::map<int, data_structures::decoration> no_decorations;
        // Evasion is the seventh tree and stays inactive
        data_structures::armor_set set = set_of_points({{2, 10}, {4, 10}}, {{6, 10}, {8, 10}}, {{10, 10}, {12, 10}}, {{14, 10}});
        set.finalize(data.get_skills(), no_decorations);
        CHECK(search_logic::condition_branches::of({{}, {threshold_group({"Evasion +1", "Guts"}, {}, 1)}, std::nullopt}, data).is_accepted(set, 1000));
        CHECK(!search_logic::condition_branches::of(threshold_group::all_of({"Evasion +1", "Guts"}), data).is_accepted(set, 1000));
    }

    void test_tree_counts_a_penalty_of_a_group_skill() {
        using search_logic::threshold_group;
        std::mt19937 random(1);
        const data_structures::game_data data = make_random_game_data(random);
        const std::map<int, data_structures::decoration> no_decorations;
        data_structures::armor_set set = set_of_points({{2, -10}, {4, 10}}, {}, {}, {});
        set.finalize(data.get_skills(), no_decorations);
        const auto one_of = search_logic::condition_branches::of({{}, {threshold_group({"Guts", "Focus"}, {}, 1)}, std::nullopt}, data);
        CHECK(!one_of.is_accepted(set, 0));
        CHECK(one_of.is_accepted(set, 1));
        CHECK(search_logic::condition_branches::of(threshold_group::all_of({"Guts -1", "Focus"}), data).is_accepted(set, 0));
    }

    // a desired threshold counts only when its skill is one of the six, a stricter threshold of the skill is fine
    // a hunter may exclude every helmet, then no set exists and the search says so without an error
    void test_search_with_a_type_fully_excluded() {
        std::mt19937 random(1);
        const data_structures::game_data data = make_random_game_data(random);
        std::vector<std::string> helmets;
        for (const data_structures::armor_piece_record& record : data.get_armor_pieces()) {
            if (record.get_piece()->get_type() == data_structures::armor_piece_type::HELMET) {
                helmets.push_back(record.get_piece()->get_name());
            }
        }
        CHECK(helmets.size() == 5);
        const data_structures::game_data without_helmets = search_logic::apply_exclusions(data, no_recipes(), excluding(helmets, {}, {}));
        CHECK(without_helmets.get_armor_pieces().size() == data.get_armor_pieces().size() - 5);
        CHECK(tests::printed_search(
                  without_helmets,
                  search_request(threshold_group::all_of({"Guts"}), hunter_class::blademaster, hunter_sex::male).with_weapon_decoration_slots(3).with_max_solutions(10), 2)
                  .get_sets()
                  .empty());
    }

    void test_search_rejects_an_inactive_desired_skill() {
        std::mt19937 random(1);
        const data_structures::game_data data = make_random_game_data(random);
        const std::map<int, data_structures::decoration> no_decorations;
        data_structures::armor_set seven = set_of_points({{2, 10}, {4, 10}}, {{6, 10}, {8, 20}}, {{10, 10}, {12, 10}}, {{14, 10}});
        seven.finalize(data.get_skills(), no_decorations);
        CHECK(!flat(data, data.thresholds_of_names({"Evasion +1"})).is_accepted(seven, 1000));
        CHECK(flat(data, data.thresholds_of_names({"Guts", "Sharpness +1"})).is_accepted(seven, 0));
        CHECK(flat(data, data.thresholds_of_names({"Attack Up (Small)"})).is_accepted(seven, 0));
        // without Guts, Evasion moves up to the sixth slot
        data_structures::armor_set six = set_of_points({{4, 10}}, {{6, 10}, {8, 20}}, {{10, 10}, {12, 10}}, {{14, 10}});
        six.finalize(data.get_skills(), no_decorations);
        CHECK(flat(data, data.thresholds_of_names({"Evasion +1"})).is_accepted(six, 0));
        // a threshold the points do not reach is not accepted, and neither are penalties above the limit
        CHECK(!flat(data, data.thresholds_of_names({"Guts"})).is_accepted(six, 1000));
        data_structures::armor_set penalised = set_of_points({{2, 10}, {4, -10}}, {}, {}, {});
        penalised.finalize(data.get_skills(), no_decorations);
        CHECK(!flat(data, data.thresholds_of_names({"Guts"})).is_accepted(penalised, 0));
        CHECK(flat(data, data.thresholds_of_names({"Guts"})).is_accepted(penalised, 1));
    }

    // --max-negative-thresholds limits the unwanted penalties, a desired negative threshold is not one
    void test_desired_negative_threshold_is_not_a_penalty() {
        std::mt19937 random(1);
        const data_structures::game_data data = make_random_game_data(random);
        const std::map<int, data_structures::decoration> no_decorations;
        const std::vector<data_structures::skill_threshold> distraction = data.thresholds_of_names({"Distraction"});
        data_structures::armor_set desired_only = set_of_points({{4, -10}}, {}, {}, {});
        desired_only.finalize(data.get_skills(), no_decorations);
        CHECK(flat(data, distraction).is_accepted(desired_only, 0));
        data_structures::armor_set with_penalty = set_of_points({{4, -10}, {2, -10}}, {}, {}, {});
        with_penalty.finalize(data.get_skills(), no_decorations);
        CHECK(!flat(data, distraction).is_accepted(with_penalty, 0));
        CHECK(flat(data, distraction).is_accepted(with_penalty, 1));
    }

    // Defense -20 behind six skills is not active, so the cut must not count it against the set
    void test_search_keeps_a_set_with_an_inactive_penalty() {
        std::map<int, data_structures::skill_with_thresholds> skills;
        skills.emplace(1, data_structures::skill_with_thresholds(1, data_structures::skill_names::TORSO_INC));
        for (int skill = 2; skill <= 7; skill++) {
            const std::string name = "Skill " + std::to_string(skill);
            skills.emplace(skill, data_structures::skill_with_thresholds(skill, name, {{skill, skill * 10, name + " +1", 10}}));
        }
        skills.emplace(9, data_structures::skill_with_thresholds(9, data_structures::skill_names::DEFENCE, {{9, 90, "Defense -20", -10}, {9, 91, "Defense +20", 10}}));
        add_resistance_skills(skills);
        // the lower helmet id wins a tie on defence
        std::vector<data_structures::armor_piece_record> pieces = {
            make_record(101, 1, 60, 0, {{2, 10}, {3, 10}}), make_record(100, 1, 50, 0, {{2, 10}, {3, 10}}), make_record(200, 2, 50, 0, {{4, 10}, {5, 10}}),
            make_record(300, 3, 50, 0, {{6, 10}, {7, 10}}), make_record(400, 4, 90, 0, {{9, -10}}), make_record(401, 4, 80, 0, {}), make_record(500, 5, 50, 0, {}),
        };
        const data_structures::game_data data(std::move(pieces), {}, std::move(skills));
        const auto best =
            search_logic::search::exhaustive_sets(data, search_request(threshold_group::all_of({"Skill 2 +1"}), hunter_class::blademaster, hunter_sex::male).with_max_solutions(2));
        CHECK(best.size() == 2 && best.at(0).get_final_defence() == 300 && best.at(1).get_final_defence() == 290);
        CHECK(best.size() == 2 && best.at(1).get_helmet()->get_id() == 100);
        const auto expected =
            search_logic::set_texts(search_logic::search::exhaustive_solutions(
                                        data, search_request(threshold_group::all_of({"Skill 2 +1"}), hunter_class::blademaster, hunter_sex::male).with_max_solutions(2))
                                        .get_sets(),
                                    data);
        CHECK(search_logic::set_texts(
                  tests::printed_search(data, search_request(threshold_group::all_of({"Skill 2 +1"}), hunter_class::blademaster, hunter_sex::male).with_max_solutions(2), 1)
                      .get_sets(),
                  data) == expected);
    }

    // points below a negative threshold reach it, no slot is needed for them
    void test_search_keeps_a_reached_negative_threshold() {
        std::mt19937 random(1);
        const data_structures::game_data random_data = make_random_game_data(random);
        std::vector<data_structures::armor_piece_record> pieces = {
            make_record(100, 1, 50, 0, {{4, -12}}), make_record(200, 2, 50, 0, {}), make_record(300, 3, 50, 0, {}), make_record(400, 4, 50, 0, {}), make_record(500, 5, 50, 0, {}),
        };
        const data_structures::game_data data(std::move(pieces), random_data.get_decorations(), random_data.get_skills());
        CHECK(search_logic::search::exhaustive_sets(data,
                                                    search_request(threshold_group::all_of({"Distraction"}), hunter_class::blademaster, hunter_sex::male).with_max_solutions(10))
                  .size() == 1);
        CHECK(tests::printed_search(data, search_request(threshold_group::all_of({"Distraction"}), hunter_class::blademaster, hunter_sex::male).with_max_solutions(10), 1)
                  .get_sets()
                  .size() == 1);
    }

    // only decoration 1 with Guts +1 and Focus -1 takes the helmet's Focus -9 to Distraction
    void test_search_reaches_a_negative_threshold_with_a_decoration() {
        std::mt19937 random(1);
        const data_structures::game_data random_data = make_random_game_data(random);
        std::vector<data_structures::armor_piece_record> pieces = {
            make_record(100, 1, 50, 1, {{4, -9}}), make_record(200, 2, 50, 0, {}), make_record(300, 3, 50, 0, {}), make_record(400, 4, 50, 0, {}), make_record(500, 5, 50, 0, {}),
        };
        const data_structures::game_data data(std::move(pieces), random_data.get_decorations(), random_data.get_skills());
        const auto sets = search_logic::search::exhaustive_sets(
            data, search_request(threshold_group::all_of({"Distraction"}), hunter_class::blademaster, hunter_sex::male).with_max_solutions(10));
        CHECK(sets.size() == 1);
        CHECK((sets.size() == 1 && sets.front().get_equipped_decorations() == std::map<int, int>{{1, 1}}));
        CHECK(tests::printed_search(data, search_request(threshold_group::all_of({"Distraction"}), hunter_class::blademaster, hunter_sex::male).with_max_solutions(10), 1)
                  .get_sets()
                  .size() == 1);
    }

    bool has_decorations(const std::vector<data_structures::armor_set>& sets, const std::map<int, int>& decorations) {
        return std::ranges::any_of(sets, [&](const data_structures::armor_set& set) { return set.get_equipped_decorations() == decorations; });
    }

    // with one of Guts and Focus asked for, the search keeps a redundant Guts jewel, as it does without groups (user 2026-11-15)
    void test_tree_search_keeps_a_redundant_decoration() {
        std::mt19937 random(1);
        const data_structures::game_data random_data = make_random_game_data(random);
        std::vector<data_structures::armor_piece_record> pieces = {
            make_record(100, 1, 10, 3, {}), make_record(200, 2, 10, 1, {}), make_record(300, 3, 10, 1, {}), make_record(400, 4, 10, 0, {}), make_record(500, 5, 10, 0, {}),
        };
        const data_structures::decoration small_jewel(1, "small guts jewel", 1, {{2, 3}});
        const data_structures::decoration large_jewel(2, "large guts jewel", 3, {{2, 7}});
        const data_structures::decoration focus_jewel(3, "focus jewel", 1, {{4, 5}});
        const data_structures::game_data data(std::move(pieces), {small_jewel, large_jewel, focus_jewel}, random_data.get_skills());
        const search_logic::threshold_group one_of_guts_focus({"Guts", "Focus"}, {}, 1);
        const auto check_sets = [&](const std::vector<data_structures::armor_set>& sets) {
            // two small Guts jewels beside the large one, as the search of the Guts branch alone finds them
            CHECK(has_decorations(sets, {{1, 2}, {2, 1}}));
            CHECK(has_decorations(sets, {{3, 2}}));
        };
        check_sets(search_logic::search::exhaustive_sets(data, search_request(one_of_guts_focus, hunter_class::blademaster, hunter_sex::male)));
        check_sets(tests::printed_search(data, search_request(one_of_guts_focus, hunter_class::blademaster, hunter_sex::male), 4).get_sets());
    }

    // without groups the search keeps every combination it finds, also two small Guts jewels beside a large one that reaches the threshold with one of them
    void test_flat_search_keeps_a_redundant_decoration() {
        std::mt19937 random(1);
        const data_structures::game_data random_data = make_random_game_data(random);
        std::vector<data_structures::armor_piece_record> pieces = {
            make_record(100, 1, 10, 3, {}), make_record(200, 2, 10, 1, {}), make_record(300, 3, 10, 1, {}), make_record(400, 4, 10, 0, {}), make_record(500, 5, 10, 0, {}),
        };
        const data_structures::decoration small_jewel(1, "small guts jewel", 1, {{2, 3}});
        const data_structures::decoration large_jewel(2, "large guts jewel", 3, {{2, 7}});
        const data_structures::game_data data(std::move(pieces), {small_jewel, large_jewel}, random_data.get_skills());
        const std::map<int, int> redundant = {{1, 2}, {2, 1}};
        const auto has_redundant = [&](const std::vector<data_structures::armor_set>& sets) {
            return std::ranges::any_of(sets, [&](const data_structures::armor_set& set) { return set.get_equipped_decorations() == redundant; });
        };
        CHECK(has_redundant(search_logic::search::exhaustive_sets(data, search_request(threshold_group::all_of({"Guts"}), hunter_class::blademaster, hunter_sex::male))));
        CHECK(has_redundant(tests::printed_search(data, search_request(threshold_group::all_of({"Guts"}), hunter_class::blademaster, hunter_sex::male), 4).get_sets()));
    }

    // six filler skills below Guts, Focus 3 and Guts 11 with a negative threshold, for the sets where the pieces meet one branch and the decorations another
    std::map<int, data_structures::skill_with_thresholds> skills_of_two_branches() {
        std::map<int, data_structures::skill_with_thresholds> all_skills = skills_with_defence();
        for (const int skill : {2, 4, 5, 6, 8, 10}) {
            const std::string name = "Skill " + std::to_string(skill);
            all_skills.emplace(skill, data_structures::skill_with_thresholds(skill, name, {{skill, skill * 10, name + " +1", 10}}));
        }
        all_skills.emplace(3, data_structures::skill_with_thresholds(3, "Focus", {{3, 31, "Focus", 10}}));
        all_skills.emplace(11, data_structures::skill_with_thresholds(11, "Guts", {{11, 110, "Guts -1", -10}, {11, 111, "Guts", 10}}));
        return all_skills;
    }

    // the pieces meet Guts as the seventh skill, the Focus jewel meets the other branch and pushes Guts out of the six
    void test_tree_decorates_past_a_branch_without_a_slot() {
        std::vector<data_structures::armor_piece_record> pieces = {
            make_record(100, 1, 50, 0, {{2, 10}, {4, 10}}), make_record(200, 2, 50, 0, {{5, 10}, {6, 10}}), make_record(300, 3, 50, 0, {{8, 10}, {10, 10}}),
            make_record(400, 4, 50, 0, {{11, 10}}), make_record(500, 5, 50, 3, {}),
        };
        const data_structures::game_data data(std::move(pieces), {data_structures::decoration(1, "focus jewel", 3, {{3, 10}})}, skills_of_two_branches());
        const search_logic::threshold_group one_of({}, {search_logic::threshold_group({"Guts", "Focus"}, {}, 1)}, std::nullopt);
        const std::map<int, int> focus_jewel = {{1, 1}};
        CHECK(has_decorations(
            search_logic::search::exhaustive_sets(data, search_request(threshold_group::all_of({"Focus"}), hunter_class::blademaster, hunter_sex::male).with_max_solutions(10)),
            focus_jewel));
        CHECK(
            has_decorations(search_logic::search::exhaustive_sets(data, search_request(one_of, hunter_class::blademaster, hunter_sex::male).with_max_solutions(10)), focus_jewel));
        CHECK(has_decorations(tests::printed_search(data, search_request(one_of, hunter_class::blademaster, hunter_sex::male).with_max_solutions(10), 1).get_sets(), focus_jewel));
    }

    // the pieces meet Focus with the penalty Guts -1, two Guts jewels meet the other branch and take the penalty away
    void test_tree_decorates_past_a_branch_with_a_penalty() {
        std::vector<data_structures::armor_piece_record> pieces = {
            make_record(100, 1, 50, 0, {{11, -10}}), make_record(200, 2, 50, 0, {}), make_record(300, 3, 50, 0, {}),
            make_record(400, 4, 50, 0, {{3, 10}}), make_record(500, 5, 50, 2, {}),
        };
        const data_structures::game_data data(std::move(pieces), {data_structures::decoration(1, "guts jewel", 1, {{11, 10}})}, skills_of_two_branches());
        const search_logic::threshold_group one_of({}, {search_logic::threshold_group({"Guts", "Focus"}, {}, 1)}, std::nullopt);
        const std::map<int, int> two_guts_jewels = {{1, 2}};
        CHECK(has_decorations(
            search_logic::search::exhaustive_sets(
                data, search_request(threshold_group::all_of({"Guts"}), hunter_class::blademaster, hunter_sex::male).with_max_solutions(10).with_max_negative_thresholds(0)),
            two_guts_jewels));
        CHECK(has_decorations(
            search_logic::search::exhaustive_sets(data, search_request(one_of, hunter_class::blademaster, hunter_sex::male).with_max_solutions(10).with_max_negative_thresholds(0)),
            two_guts_jewels));
        CHECK(has_decorations(
            tests::printed_search(data, search_request(one_of, hunter_class::blademaster, hunter_sex::male).with_max_solutions(10).with_max_negative_thresholds(0), 1).get_sets(),
            two_guts_jewels));
    }

    // the order of the types in partial_set and search_bounds
    const std::array<data_structures::armor_piece_type, 5> TYPE_ORDER = {
        data_structures::armor_piece_type::HELMET, data_structures::armor_piece_type::PLATE, data_structures::armor_piece_type::GAUNTLETS,
        data_structures::armor_piece_type::WAIST, data_structures::armor_piece_type::LEGGINGS,
    };

    using pieces_per_type = std::array<std::vector<std::shared_ptr<const data_structures::armor_piece>>, 5>;

    std::array<std::vector<search_logic::piece_group>, 5> groups_of(const pieces_per_type& pieces, const std::vector<data_structures::skill_threshold>& desired,
                                                                   const search_logic::defence_ranking& ranking) {
        std::array<std::vector<search_logic::piece_group>, 5> groups;
        for (size_t index = 0; index < pieces.size(); index++) {
            groups.at(index) = search_logic::group_by_profile(pieces.at(index), desired, 1, ranking.get_skill_ids());
        }
        return groups;
    }

    // the given pieces in the order of the types, Torso Inc is skill 1 as in make_random_game_data
    search_logic::partial_set partial_of(const std::vector<std::shared_ptr<const data_structures::armor_piece>>& chosen, const int weapon_slots,
                                         const std::vector<data_structures::skill_threshold>& desired, const search_logic::defence_ranking& ranking) {
        search_logic::partial_set partial(weapon_slots, desired.size(), ranking.get_skill_ids().size());
        for (size_t index = 0; index < chosen.size(); index++) {
            const data_structures::armor_piece& piece = *chosen.at(index);
            partial = partial.with(TYPE_ORDER.at(index), search_logic::profile_of(piece, desired, 1, ranking.get_skill_ids()), ranking.piece_value(piece));
        }
        return partial;
    }

    // a condition on random data with a random number of weapon slots and 30 random sets of candidates
    // more trees take a slot than the game activates, so the rule of six decides which skills the set has
    bool hits_the_six_skill_limit(const data_structures::armor_set& finalized) {
        const auto slots = std::ranges::count_if(finalized.get_sum_skill_points(), [](const auto& skill) { return skill.second >= 10 || skill.second <= -10; });
        return slots > data_structures::armor_set::max_active_skills;
    }

    struct sampled_case {
        std::shared_ptr<const data_structures::game_data> data;
        std::shared_ptr<const pieces_per_type> candidates;
        search_logic::threshold_group condition;
        int weapon_slots;
        std::vector<std::vector<std::shared_ptr<const data_structures::armor_piece>>> samples;
        bool tree;
    };

    // 40 rounds of random data, every condition on each, drawn in one sequence so that the cases do not depend on how they are worked through
    std::vector<sampled_case> draw_sampled_cases(const unsigned int seed, const std::vector<search_logic::threshold_group>& conditions, const bool tree) {
        std::vector<sampled_case> cases;
        std::mt19937 random(seed);
        for (int round = 0; round < 40; round++) {
            const auto data = std::make_shared<const data_structures::game_data>(make_random_game_data(random));
            auto candidates = std::make_shared<pieces_per_type>();
            for (size_t index = 0; index < TYPE_ORDER.size(); index++) {
                candidates->at(index) = search_logic::armor_candidates(*data, TYPE_ORDER.at(index), hunter_class::blademaster, hunter_sex::male);
            }
            for (const search_logic::threshold_group& condition : conditions) {
                sampled_case one{data, candidates, condition, static_cast<int>(random() % 4), {}, tree};
                for (int sample = 0; sample < 30; sample++) {
                    std::vector<std::shared_ptr<const data_structures::armor_piece>> chosen;
                    for (const auto& of_type : *candidates) {
                        chosen.push_back(of_type.at(random() % of_type.size()));
                    }
                    one.samples.push_back(std::move(chosen));
                }
                cases.push_back(std::move(one));
            }
        }
        return cases;
    }

    std::vector<search_logic::threshold_group> all_of_each(const std::vector<std::vector<std::string>>& threshold_sets) {
        std::vector<search_logic::threshold_group> conditions;
        for (const auto& names : threshold_sets) {
            conditions.push_back(search_logic::threshold_group::all_of(names));
        }
        return conditions;
    }

    // every case of the flat sets and of the trees, each on its own random sequence
    std::vector<sampled_case> flat_and_tree_cases(const unsigned int flat_seed, const std::vector<std::vector<std::string>>& threshold_sets,
                                                  const std::vector<search_logic::threshold_group>& trees) {
        std::vector<sampled_case> cases = draw_sampled_cases(flat_seed, all_of_each(threshold_sets), false);
        std::ranges::move(draw_sampled_cases(20261114, trees, true), std::back_inserter(cases));
        return cases;
    }

    // the bounds of every partial set of a solution are at least the defence of the solution
    void test_bounds_never_cut_a_solution() {
        const std::vector<std::vector<std::string>> threshold_sets = {
            {"Guts"}, {"Guts", "Focus"}, {"Attack Up (Large)"}, {"Guts", "Focus", "Attack Up (Small)"},
            {"Distraction", "Guts"}, {"Guts -1", "Attack Up (Small)"}, {"Attack Down (Small)", "Focus"},
        };
        const std::vector<sampled_case> cases = flat_and_tree_cases(20261109, threshold_sets, test_trees());
        std::atomic<int> checked_solutions = 0;
        std::atomic<int> checked_tree_solutions = 0;
        std::atomic<int> six_skill_solutions = 0;
        in_parallel(cases.size(), [&](const std::size_t case_index) {
            const sampled_case& one = cases.at(case_index);
            const data_structures::game_data& data = *one.data;
            const search_logic::defence_ranking ranking{search_logic::stat_altering_skills(data.get_skills())};
            const std::vector<data_structures::skill_threshold> named = data.thresholds_of_names(one.condition.all_names());
            const search_logic::condition_branches condition = search_logic::condition_branches::of(one.condition, data);
            const std::vector<data_structures::skill_threshold>& desired = condition.get_thresholds();
            std::map<int, data_structures::decoration> decorations;
            for (const data_structures::decoration& jewel : data.get_decorations()) {
                if (search_logic::is_decoration_candidate(jewel, named)) {
                    decorations.emplace(jewel.get_id(), jewel);
                }
            }
            const search_logic::search_bounds bounds(groups_of(*one.candidates, desired, ranking), condition, search_logic::best_points_per_slot(decorations),
                                                     search_logic::best_negative_points_per_slot(decorations), ranking);
            for (const auto& chosen : one.samples) {
                std::vector<data_structures::armor_piece_record> records;
                for (const auto& piece : chosen) {
                    for (const data_structures::armor_piece_record& record : data.get_armor_pieces()) {
                        if (record.get_piece() == piece) {
                            records.push_back(record);
                        }
                    }
                }
                const data_structures::game_data one_set(std::move(records), data.get_decorations(), data.get_skills());
                for (const data_structures::armor_set& solution : search_logic::search::exhaustive_sets(
                         one_set,
                         search_request(one.condition, hunter_class::blademaster, hunter_sex::male).with_weapon_decoration_slots(one.weapon_slots).with_max_solutions(1000))) {
                    (one.tree ? checked_tree_solutions : checked_solutions)++;
                    six_skill_solutions += hits_the_six_skill_limit(solution) ? 1 : 0;
                    for (size_t filled = 0; filled <= chosen.size(); filled++) {
                        const search_logic::partial_set partial = partial_of({chosen.begin(), chosen.begin() + static_cast<std::ptrdiff_t>(filled)}, one.weapon_slots, desired, ranking);
                        const std::optional<int> best = bounds.best_value(partial);
                        CHECK(best.has_value());
                        CHECK(best.has_value() && *best >= solution.get_final_defence());
                        CHECK(bounds.coarse_value(partial) >= solution.get_final_defence());
                        CHECK(bounds.completion_fits(partial));
                    }
                }
            }
        });
        std::cout << "solutions checked against the bounds: " << checked_solutions << ", of trees " << checked_tree_solutions << ", past six skills " << six_skill_solutions << "\n";
        CHECK(checked_solutions >= 1000);
        CHECK(checked_tree_solutions > 0);
        CHECK(six_skill_solutions > 0);
    }

    // the front fits a partial set exactly when a completion with every candidate passes the slot check of best_value
    void test_completion_front_matches_every_completion() {
        // Recoil has no decoration, so its missing points never fit
        const std::vector<std::vector<std::string>> threshold_sets = {{"Guts"}, {"Guts", "Focus"}, {"Attack Up (Large)"}, {"Guts", "Focus", "Attack Up (Small)"},
                                                                      {"Guts", "Recoil Reduction +1"}, {"Guts", "Distraction"}};
        const std::vector<sampled_case> cases = flat_and_tree_cases(20261112, threshold_sets, test_trees());
        std::atomic<int> fitting = 0;
        std::atomic<int> not_fitting = 0;
        std::atomic<int> tree_fitting = 0;
        std::atomic<int> tree_not_fitting = 0;
        in_parallel(cases.size(), [&](const std::size_t case_index) {
            const sampled_case& one = cases.at(case_index);
            const data_structures::game_data& data = *one.data;
            const pieces_per_type& candidates = *one.candidates;
            const search_logic::defence_ranking ranking{search_logic::stat_altering_skills(data.get_skills())};
            const std::vector<data_structures::skill_threshold> named = data.thresholds_of_names(one.condition.all_names());
            const search_logic::condition_branches condition = search_logic::condition_branches::of(one.condition, data);
            const std::vector<data_structures::skill_threshold>& desired = condition.get_thresholds();
            std::map<int, data_structures::decoration> decorations;
            for (const data_structures::decoration& jewel : data.get_decorations()) {
                if (search_logic::is_decoration_candidate(jewel, named)) {
                    decorations.emplace(jewel.get_id(), jewel);
                }
            }
            const auto groups = groups_of(candidates, desired, ranking);
            const std::map<int, double> points_per_slot = search_logic::best_points_per_slot(decorations);
            // the front skips negative thresholds, so the measure takes a slot that removes any number of their points
            std::map<int, double> any_negative;
            for (const data_structures::skill_threshold& threshold : desired) {
                any_negative.emplace(threshold.get_skill_id(), std::numeric_limits<double>::infinity());
            }
            const search_logic::search_bounds bounds(groups, condition, points_per_slot, any_negative, ranking);
            const search_logic::completion_front front(groups, condition, points_per_slot);
            // every completion of the remaining types, on the full set best_value has a value exactly when the slots suffice
            const std::function<bool(const search_logic::partial_set&, size_t)> any_completion_fits = [&](const search_logic::partial_set& so_far, const size_t type_index) {
                if (type_index == candidates.size()) {
                    return bounds.best_value(so_far).has_value();
                }
                for (const auto& piece : candidates.at(type_index)) {
                    const search_logic::piece_profile profile = search_logic::profile_of(*piece, desired, 1, ranking.get_skill_ids());
                    if (any_completion_fits(so_far.with(TYPE_ORDER.at(type_index), profile, ranking.piece_value(*piece)), type_index + 1)) {
                        return true;
                    }
                }
                return false;
            };
            for (const auto& chosen : one.samples) {
                for (size_t filled = 0; filled <= chosen.size(); filled++) {
                    const search_logic::partial_set partial = partial_of({chosen.begin(), chosen.begin() + static_cast<std::ptrdiff_t>(filled)}, one.weapon_slots, desired, ranking);
                    const bool expected = any_completion_fits(partial, filled);
                    CHECK(front.fits(partial) == expected);
                    CHECK(bounds.completion_fits(partial) == expected);
                    // with every branch alive, the branches left alive fit exactly when some completion does
                    const std::vector<char> all_alive(condition.get_branches().size(), 1);
                    std::vector<char> still_alive;
                    CHECK(bounds.completion_fits(partial, all_alive, still_alive) == expected);
                    CHECK(std::ranges::any_of(still_alive, [](const char alive) { return alive != 0; }) == expected);
                    if (one.tree) {
                        (expected ? tree_fitting : tree_not_fitting)++;
                    }
                    else {
                        (expected ? fitting : not_fitting)++;
                    }
                }
            }
        });
        std::cout << "completion front: " << fitting << " fit, " << not_fitting << " do not, of trees " << tree_fitting << " fit, " << tree_not_fitting << " do not\n";
        CHECK(fitting > 0);
        CHECK(not_fitting > 0);
        CHECK(tree_fitting > 0);
        CHECK(tree_not_fitting > 0);
    }

    // without a candidate of one type nothing fits, even a desired skill the pieces cannot miss
    void test_completion_front_without_candidates() {
        std::mt19937 random(1);
        const data_structures::game_data data = make_random_game_data(random);
        std::vector<std::string> helmets;
        for (const data_structures::armor_piece_record& record : data.get_armor_pieces()) {
            if (record.get_piece()->get_type() == data_structures::armor_piece_type::HELMET) {
                helmets.push_back(record.get_piece()->get_name());
            }
        }
        const data_structures::game_data without_helmets = search_logic::apply_exclusions(data, no_recipes(), excluding(helmets, {}, {}));
        const search_logic::defence_ranking ranking{search_logic::stat_altering_skills(data.get_skills())};
        const std::vector<data_structures::skill_threshold> desired = data.thresholds_of_names({"Distraction"});
        pieces_per_type all;
        pieces_per_type no_helmets;
        for (size_t index = 0; index < TYPE_ORDER.size(); index++) {
            all.at(index) = search_logic::armor_candidates(data, TYPE_ORDER.at(index), hunter_class::blademaster, hunter_sex::male);
            no_helmets.at(index) = search_logic::armor_candidates(without_helmets, TYPE_ORDER.at(index), hunter_class::blademaster, hunter_sex::male);
        }
        CHECK(no_helmets.at(0).empty());
        const search_logic::completion_front with_every_type(groups_of(all, desired, ranking), flat(data, desired), {});
        CHECK(with_every_type.fits(partial_of({}, 0, desired, ranking)));
        const search_logic::completion_front front(groups_of(no_helmets, desired, ranking), flat(data, desired), {});
        CHECK(!front.fits(partial_of({}, 0, desired, ranking)));
        CHECK(!front.fits(partial_of({}, 3, desired, ranking)));
    }

    // the points of the plate count once per Torso Inc, also for the Torso Inc pieces not chosen yet
    void test_bounds_count_torso_inc_on_plate() {
        std::mt19937 random(1);
        const data_structures::game_data data = make_random_game_data(random);
        const search_logic::defence_ranking ranking{search_logic::stat_altering_skills(data.get_skills())};
        const std::vector<data_structures::skill_threshold> desired = data.thresholds_of_names({"Guts"});
        const pieces_per_type pieces = {{
            {make_piece(10, 1, 50, 0, {})}, {make_piece(20, 2, 50, 0, {{2, 4}})}, {make_piece(30, 3, 50, 0, {{1, 1}}), make_piece(31, 3, 40, 0, {})},
            {make_piece(40, 4, 50, 0, {{1, 1}}), make_piece(41, 4, 40, 0, {})}, {make_piece(50, 5, 50, 0, {})},
        }};
        // no decorations
        const search_logic::search_bounds bounds(groups_of(pieces, desired, ranking), flat(data, desired), {}, {}, ranking);
        const std::optional<int> with_torso_inc = bounds.best_value(partial_of({pieces[0][0], pieces[1][0], pieces[2][0], pieces[3][0], pieces[4][0]}, 0, desired, ranking));
        CHECK(with_torso_inc.has_value() && *with_torso_inc == 250);
        const search_logic::partial_set helmet_and_plate = partial_of({pieces[0][0], pieces[1][0]}, 0, desired, ranking);
        CHECK(helmet_and_plate.get_filled() == 2);
        const std::optional<int> still_possible = bounds.best_value(helmet_and_plate);
        CHECK(still_possible.has_value() && *still_possible == 250);
        CHECK(!bounds.best_value(partial_of({pieces[0][0], pieces[1][0], pieces[2][1], pieces[3][1], pieces[4][0]}, 0, desired, ranking)).has_value());
    }

    // a negative threshold no completion can reach is cut, one the pieces reach is not
    void test_bounds_cut_an_unreachable_negative_threshold() {
        std::mt19937 random(1);
        const data_structures::game_data data = make_random_game_data(random);
        const search_logic::defence_ranking ranking{search_logic::stat_altering_skills(data.get_skills())};
        const std::vector<data_structures::skill_threshold> desired = data.thresholds_of_names({"Distraction"});
        const auto pieces_with = [](const std::shared_ptr<const data_structures::armor_piece>& helmet) {
            return pieces_per_type{{
                {helmet}, {make_piece(20, 2, 50, 0, {})}, {make_piece(30, 3, 50, 0, {})}, {make_piece(40, 4, 50, 0, {})}, {make_piece(50, 5, 50, 0, {})},
            }};
        };
        const pieces_per_type pieces = pieces_with(make_piece(10, 1, 50, 0, {{4, 5}}));
        const pieces_per_type reached_pieces = pieces_with(make_piece(10, 1, 50, 0, {{4, -12}}));
        const std::vector full = {pieces[0][0], pieces[1][0], pieces[2][0], pieces[3][0], pieces[4][0]};
        const std::vector reached_full = {reached_pieces[0][0], reached_pieces[1][0], reached_pieces[2][0], reached_pieces[3][0], reached_pieces[4][0]};
        const search_logic::search_bounds no_decoration(groups_of(pieces, desired, ranking), flat(data, desired), {}, {}, ranking);
        const search_logic::search_bounds with_decoration(groups_of(pieces, desired, ranking), flat(data, desired), {}, {{4, 1.0}}, ranking);
        const search_logic::search_bounds reached(groups_of(reached_pieces, desired, ranking), flat(data, desired), {}, {}, ranking);
        CHECK(!no_decoration.best_value(partial_of({}, 0, desired, ranking)).has_value());
        CHECK(!no_decoration.best_value(partial_of(full, 0, desired, ranking)).has_value());
        CHECK(!with_decoration.best_value(partial_of({}, 0, desired, ranking)).has_value());
        CHECK(reached.best_value(partial_of({}, 0, desired, ranking)).has_value());
        CHECK(reached.best_value(partial_of(reached_full, 0, desired, ranking)).has_value());
    }

    // decoration 1 gives Guts +1 and Focus -1, so one slot serves Guts and Distraction at once
    void test_one_decoration_serves_two_thresholds() {
        std::mt19937 random(1);
        const data_structures::game_data random_data = make_random_game_data(random);
        std::vector<data_structures::armor_piece_record> records = {
            make_record(100, 1, 50, 1, {{2, 9}, {4, -9}}), make_record(200, 2, 50, 0, {}), make_record(300, 3, 50, 0, {}), make_record(400, 4, 50, 0, {}), make_record(500, 5, 50, 0, {}),
        };
        pieces_per_type pieces;
        for (size_t index = 0; index < records.size(); index++) {
            pieces.at(index).push_back(records.at(index).get_piece());
        }
        const data_structures::game_data data(std::move(records), random_data.get_decorations(), random_data.get_skills());
        const std::vector<std::string> names = {"Guts", "Distraction"};
        CHECK(search_logic::search::exhaustive_sets(data, search_request(threshold_group::all_of(names), hunter_class::blademaster, hunter_sex::male).with_max_solutions(10))
                  .size() == 1);
        CHECK(
            tests::printed_search(data, search_request(threshold_group::all_of(names), hunter_class::blademaster, hunter_sex::male).with_max_solutions(10), 1).get_sets().size() ==
            1);

        const search_logic::defence_ranking ranking{search_logic::stat_altering_skills(data.get_skills())};
        const std::vector<data_structures::skill_threshold> named = data.thresholds_of_names(names);
        const std::vector<data_structures::skill_threshold> desired = search_logic::strictest_threshold_per_skill(named);
        std::map<int, data_structures::decoration> decorations;
        for (const data_structures::decoration& jewel : data.get_decorations()) {
            if (search_logic::is_decoration_candidate(jewel, named)) {
                decorations.emplace(jewel.get_id(), jewel);
            }
        }
        const search_logic::search_bounds bounds(groups_of(pieces, desired, ranking), flat(data, desired), search_logic::best_points_per_slot(decorations),
                                                 search_logic::best_negative_points_per_slot(decorations), ranking);
        CHECK(bounds.best_value(partial_of({}, 0, desired, ranking)).has_value());
        CHECK(bounds.best_value(partial_of({pieces[0][0], pieces[1][0], pieces[2][0], pieces[3][0], pieces[4][0]}, 0, desired, ranking)).has_value());
    }

    // Focus -9 and Guts -9 with one slot: decoration 1 takes a point of Focus, decoration 10 one of Guts, one slot reaches one threshold but not both
    void test_negative_thresholds_share_the_slots() {
        std::mt19937 random(1);
        const data_structures::game_data random_data = make_random_game_data(random);
        std::vector<data_structures::armor_piece_record> records = {
            make_record(100, 1, 50, 1, {{2, -9}, {4, -9}}), make_record(200, 2, 50, 0, {}), make_record(300, 3, 50, 0, {}), make_record(400, 4, 50, 0, {}), make_record(500, 5, 50, 0, {}),
        };
        pieces_per_type pieces;
        for (size_t index = 0; index < records.size(); index++) {
            pieces.at(index).push_back(records.at(index).get_piece());
        }
        const data_structures::game_data data(std::move(records), random_data.get_decorations(), random_data.get_skills());
        const search_logic::defence_ranking ranking{search_logic::stat_altering_skills(data.get_skills())};
        const auto bounds_for = [&](const std::vector<std::string>& names) {
            const std::vector<data_structures::skill_threshold> named = data.thresholds_of_names(names);
            const std::vector<data_structures::skill_threshold> desired = search_logic::strictest_threshold_per_skill(named);
            std::map<int, data_structures::decoration> decorations;
            for (const data_structures::decoration& jewel : data.get_decorations()) {
                if (search_logic::is_decoration_candidate(jewel, named)) {
                    decorations.emplace(jewel.get_id(), jewel);
                }
            }
            const search_logic::search_bounds bounds(groups_of(pieces, desired, ranking), flat(data, desired), search_logic::best_points_per_slot(decorations),
                                                     search_logic::best_negative_points_per_slot(decorations), ranking);
            return std::pair{bounds.best_value(partial_of({}, 0, desired, ranking)),
                             bounds.best_value(partial_of({pieces[0][0], pieces[1][0], pieces[2][0], pieces[3][0], pieces[4][0]}, 0, desired, ranking))};
        };
        for (const std::string name : {"Distraction", "Guts -1"}) {
            const auto [empty, full] = bounds_for({name});
            CHECK(empty.has_value() && full.has_value());
            CHECK(search_logic::search::exhaustive_sets(data, search_request(threshold_group::all_of({name}), hunter_class::blademaster, hunter_sex::male).with_max_solutions(10))
                      .size() == 1);
        }
        const std::vector<std::string> names = {"Distraction", "Guts -1"};
        const auto [empty, full] = bounds_for(names);
        CHECK(!empty.has_value());
        CHECK(!full.has_value());
        CHECK(search_logic::search::exhaustive_sets(data, search_request(threshold_group::all_of(names), hunter_class::blademaster, hunter_sex::male).with_max_solutions(10))
                  .empty());
        CHECK(
            tests::printed_search(data, search_request(threshold_group::all_of(names), hunter_class::blademaster, hunter_sex::male).with_max_solutions(10), 1).get_sets().empty());
    }

    // the only decoration for Distraction takes one point of Focus in two slots, so one missing point needs both slots of the helmet
    void test_negative_threshold_divides_by_the_rate() {
        std::mt19937 random(1);
        const data_structures::game_data random_data = make_random_game_data(random);
        const std::vector<data_structures::decoration> decorations = {data_structures::decoration(99, "jewel 99", 2, {{8, 1}, {4, -1}})};
        const std::vector<std::string> names = {"Distraction"};
        const auto check_helmet_slots = [&](const int slots, const bool fits) {
            std::vector<data_structures::armor_piece_record> records = {
                make_record(100, 1, 50, slots, {{4, -9}}), make_record(200, 2, 50, 0, {}), make_record(300, 3, 50, 0, {}), make_record(400, 4, 50, 0, {}), make_record(500, 5, 50, 0, {}),
            };
            pieces_per_type pieces;
            for (size_t index = 0; index < records.size(); index++) {
                pieces.at(index).push_back(records.at(index).get_piece());
            }
            const data_structures::game_data data(std::move(records), decorations, random_data.get_skills());
            const search_logic::defence_ranking ranking{search_logic::stat_altering_skills(data.get_skills())};
            const std::vector<data_structures::skill_threshold> desired = data.thresholds_of_names(names);
            std::map<int, data_structures::decoration> lookup;
            lookup.emplace(99, decorations.front());
            CHECK(search_logic::best_negative_points_per_slot(lookup) == (std::map<int, double>{{4, 0.5}}));
            const search_logic::search_bounds bounds(groups_of(pieces, desired, ranking), flat(data, desired), search_logic::best_points_per_slot(lookup),
                                                     search_logic::best_negative_points_per_slot(lookup), ranking);
            CHECK(bounds.best_value(partial_of({}, 0, desired, ranking)).has_value() == fits);
            CHECK(bounds.best_value(partial_of({pieces[0][0], pieces[1][0], pieces[2][0], pieces[3][0], pieces[4][0]}, 0, desired, ranking)).has_value() == fits);
            CHECK(search_logic::search::exhaustive_sets(data, search_request(threshold_group::all_of(names), hunter_class::blademaster, hunter_sex::male).with_max_solutions(10))
                      .size() == (fits ? 1U : 0U));
            CHECK(tests::printed_search(data, search_request(threshold_group::all_of(names), hunter_class::blademaster, hunter_sex::male).with_max_solutions(10), 1)
                      .get_sets()
                      .size() == (fits ? 1U : 0U));
        };
        check_helmet_slots(2, true);
        check_helmet_slots(1, false);
    }

    // the core refuses both signs of one skill, so no caller can pass them past the check
    void test_search_rejects_both_signs() {
        std::mt19937 random(1);
        const data_structures::game_data data = make_random_game_data(random);
        const std::vector<std::string> names = {"Guts", "Guts -1"};
        const auto throws_invalid_argument = [](const std::function<void()>& action) {
            try {
                action();
            }
            catch (const std::invalid_argument&) {
                return true;
            }
            return false;
        };
        CHECK(throws_invalid_argument(
            [&] { (void)tests::printed_search(data, search_request(threshold_group::all_of(names), hunter_class::blademaster, hunter_sex::male).with_max_solutions(10), 1); }));
        CHECK(throws_invalid_argument([&] {
            (void)search_logic::search::exhaustive_solutions(data,
                                                             search_request(threshold_group::all_of(names), hunter_class::blademaster, hunter_sex::male).with_max_solutions(10));
        }));
        CHECK(throws_invalid_argument([&] {
            (void)search_logic::search::exhaustive_sets(data, search_request(threshold_group::all_of(names), hunter_class::blademaster, hunter_sex::male).with_max_solutions(10));
        }));
        CHECK(!throws([&] {
            (void)tests::printed_search(data, search_request(threshold_group::all_of({"Guts", "Distraction"}), hunter_class::blademaster, hunter_sex::male).with_max_solutions(10),
                                        1);
        }));
        // setsmith-search prints the same message, one skill per line
        std::string message;
        try {
            (void)tests::printed_search(
                data, search_request(threshold_group::all_of({"Distraction", "Guts -1", "Focus", "Guts"}), hunter_class::blademaster, hunter_sex::male).with_max_solutions(10), 1);
        }
        catch (const std::invalid_argument& error) {
            message = error.what();
        }
        CHECK(message == "Both a positive and a negative threshold of:\n  Guts\n  Focus");
        // also when a slot has no candidate and nothing would be searched
        const data_structures::game_data no_pieces = make_game_data({});
        CHECK(throws_invalid_argument([&] {
            (void)tests::printed_search(no_pieces, search_request(threshold_group::all_of(names), hunter_class::blademaster, hunter_sex::male).with_max_solutions(10), 1);
        }));
        CHECK(throws_invalid_argument([&] {
            (void)search_logic::search::exhaustive_solutions(no_pieces,
                                                             search_request(threshold_group::all_of(names), hunter_class::blademaster, hunter_sex::male).with_max_solutions(10));
        }));
    }

    // the slot sums count a decoration once per sign, so a candidate with two skills of one sign stops the search instead of losing sets
    void test_search_rejects_two_skills_of_one_sign() {
        std::mt19937 random(1);
        const data_structures::game_data random_data = make_random_game_data(random);
        const auto with_decoration = [&](std::map<int, int> skills) {
            std::vector<data_structures::decoration> decorations = random_data.get_decorations();
            decorations.emplace_back(data_structures::decoration(99, "jewel 99", 2, std::move(skills)));
            return data_structures::game_data(random_data.get_armor_pieces(), std::move(decorations), random_data.get_skills());
        };
        const auto throws_logic_error = [](const std::function<void()>& action) {
            try {
                action();
            }
            catch (const std::logic_error&) {
                return true;
            }
            return false;
        };
        const data_structures::game_data two_negative = with_decoration({{2, 1}, {4, -1}, {8, -1}});
        CHECK(throws_logic_error([&] {
            (void)tests::printed_search(two_negative, search_request(threshold_group::all_of({"Distraction"}), hunter_class::blademaster, hunter_sex::male).with_max_solutions(10),
                                        1);
        }));
        CHECK(throws_logic_error([&] {
            (void)search_logic::search::exhaustive_solutions(
                two_negative, search_request(threshold_group::all_of({"Distraction"}), hunter_class::blademaster, hunter_sex::male).with_max_solutions(10));
        }));
        const data_structures::game_data two_positive = with_decoration({{2, 1}, {4, 1}});
        CHECK(throws_logic_error([&] {
            (void)tests::printed_search(two_positive, search_request(threshold_group::all_of({"Guts"}), hunter_class::blademaster, hunter_sex::male).with_max_solutions(10), 1);
        }));
        // not a candidate, the bounds never see it
        CHECK(!throws([&] {
            (void)tests::printed_search(two_negative,
                                        search_request(threshold_group::all_of({"Attack Up (Small)"}), hunter_class::blademaster, hunter_sex::male).with_max_solutions(10), 1);
        }));
    }

    void test_defence_ranking() {
        std::map<int, data_structures::skill_with_thresholds> skills = make_game_data({}).get_skills();
        // stat_altering_skills needs Torso Inc and the resistance skills, which make_game_data does not have
        skills.emplace(1, data_structures::skill_with_thresholds(1, data_structures::skill_names::TORSO_INC));
        add_resistance_skills(skills);
        const search_logic::defence_ranking ranking{search_logic::stat_altering_skills(skills)};
        CHECK(ranking.get_skill_ids() == std::vector<int>{6});
        CHECK(ranking.effect_for_points({15}) == 30);
        CHECK(ranking.effect_for_points({10}) == 20);
        CHECK(ranking.effect_for_points({9}) == 0);
        CHECK(ranking.effect_for_points({-10}) == 0);
        CHECK(ranking.max_effect() == 30);
        CHECK(ranking.piece_value(*make_piece(7, 1, 52, 0, {})) == 52);
    }

    // the search cuts and groups, the exhaustive search does neither, so equal results show the cuts drop nothing
    void test_search_matches_exhaustive() {
        const std::vector<std::vector<std::string>> threshold_sets = {
            {"Guts"}, {"Guts", "Focus"}, {"Attack Up (Large)"}, {"Guts", "Focus", "Attack Up (Small)"},
            {"Distraction", "Guts"}, {"Defense +20", "Focus"}, {"Recoil Reduction +1", "Guts"},
            {"Guts -1"}, {"Attack Down (Small)", "Focus"}, {"Defense +20", "Guts -1"},
        };
        struct search_case {
            std::shared_ptr<const data_structures::game_data> data;
            search_logic::threshold_group condition;
            int weapon_slots;
            int max_negative;
        };
        // the same exhaustive comparison for every case, returns whether the search found sets
        const auto matches_exhaustive = [](const search_case& one) {
            const search_request request = search_request(one.condition, hunter_class::blademaster, hunter_sex::male)
                                               .with_weapon_decoration_slots(one.weapon_slots)
                                               .with_max_solutions(20)
                                               .with_max_negative_thresholds(one.max_negative);
            const search_logic::search_result exhaustive = search_logic::search::exhaustive_solutions(*one.data, request);
            const auto expected = search_logic::set_texts(exhaustive.get_sets(), *one.data);
            CHECK(search_logic::set_texts(tests::printed_search(*one.data, request, 1).get_sets(), *one.data) == expected);
            CHECK(search_logic::set_texts(tests::printed_search(*one.data, request, 4).get_sets(), *one.data) == expected);
            return !expected.empty();
        };
        std::vector<search_case> cases;
        std::mt19937 random(20261108);
        for (int round = 0; round < 40; round++) {
            const auto data = std::make_shared<const data_structures::game_data>(make_random_game_data(random));
            for (const auto& thresholds : threshold_sets) {
                const int weapon_slots = static_cast<int>(random() % 4);
                const int max_negative = std::array{1000, 0, 1}.at(random() % 3);
                cases.push_back({data, search_logic::threshold_group::all_of(thresholds), weapon_slots, max_negative});
            }
        }
        const std::size_t flat_count = cases.size();
        std::mt19937 tree_random(20261114);
        for (int round = 0; round < 40; round++) {
            const auto data = std::make_shared<const data_structures::game_data>(make_random_game_data(tree_random));
            for (const search_logic::threshold_group& tree : test_trees()) {
                const int weapon_slots = static_cast<int>(tree_random() % 4);
                const int max_negative = std::array{1000, 0, 1}.at(tree_random() % 3);
                cases.push_back({data, tree, weapon_slots, max_negative});
            }
        }
        std::vector<char> found(cases.size(), 0);
        in_parallel(cases.size(), [&](const std::size_t index) { found.at(index) = matches_exhaustive(cases.at(index)) ? 1 : 0; });
        const auto non_empty = std::count(found.begin(), found.begin() + static_cast<std::ptrdiff_t>(flat_count), 1);
        const auto tree_non_empty = std::count(found.begin() + static_cast<std::ptrdiff_t>(flat_count), found.end(), 1);
        // two empty results would agree on anything, so most of the 400 searches have to find sets
        std::cout << "searches with solutions: " << non_empty << " of 400\n";
        CHECK(non_empty >= 280);
        std::cout << "tree searches with solutions: " << tree_non_empty << " of 240\n";
        CHECK(tree_non_empty >= 120);
    }

    // a tree finds a set exactly when one of its branches does, as a search without groups, and the best set has the best defence of the branches
    void test_tree_search_matches_branch_searches() {
        struct tree_case {
            std::shared_ptr<const data_structures::game_data> data;
            search_logic::threshold_group tree;
            int weapon_slots;
        };
        std::vector<tree_case> cases;
        std::mt19937 random(20261114);
        for (int round = 0; round < 40; round++) {
            const auto data = std::make_shared<const data_structures::game_data>(make_random_game_data(random));
            for (const search_logic::threshold_group& tree : test_trees()) {
                cases.push_back({data, tree, static_cast<int>(random() % 4)});
            }
        }
        std::vector<char> found(cases.size(), 0);
        in_parallel(cases.size(), [&](const std::size_t index) {
            const tree_case& one = cases.at(index);
            const search_logic::search_result tree_result = tests::printed_search(
                *one.data, search_request(one.tree, hunter_class::blademaster, hunter_sex::male).with_weapon_decoration_slots(one.weapon_slots).with_max_solutions(1), 4);
            const search_logic::condition_branches condition = search_logic::condition_branches::of(one.tree, *one.data);
            std::optional<int> best_branch_defence;
            for (const std::vector<std::size_t>& branch : condition.get_branches()) {
                std::vector<std::string> names;
                for (const std::size_t threshold_index : branch) {
                    names.push_back(condition.get_thresholds().at(threshold_index).get_name());
                }
                const search_logic::search_result branch_result = tests::printed_search(*one.data,
                                                                                        search_request(threshold_group::all_of(names), hunter_class::blademaster, hunter_sex::male)
                                                                                            .with_weapon_decoration_slots(one.weapon_slots)
                                                                                            .with_max_solutions(1),
                                                                                        4);
                if (!branch_result.get_sets().empty()) {
                    best_branch_defence = std::max(best_branch_defence.value_or(std::numeric_limits<int>::min()), branch_result.get_sets().front().get_final_defence());
                }
            }
            const bool tree_found = !tree_result.get_sets().empty();
            CHECK(tree_found == best_branch_defence.has_value());
            if (tree_found && best_branch_defence.has_value()) {
                CHECK(tree_result.get_sets().front().get_final_defence() == *best_branch_defence);
            }
            found.at(index) = tree_found ? 1 : 0;
        });
        const auto with_solutions = std::count(found.begin(), found.end(), 1);
        std::cout << "branch comparisons with solutions: " << with_solutions << " of 240\n";
        CHECK(with_solutions >= 120);
    }

    // the pieces and the decorations of a set, what tells two sets apart in a list of them
    using set_key = std::tuple<std::array<int, 5>, std::map<int, int>, std::map<int, int>>;

    set_key key_of(const data_structures::armor_set& set) {
        return {{set.get_helmet()->get_id(), set.get_plate()->get_id(), set.get_gauntlets()->get_id(), set.get_waist()->get_id(), set.get_leggings()->get_id()},
                set.get_equipped_decorations(), set.get_plate_decorations()};
    }

    // every set the exhaustive search of one branch finds, the exhaustive search of the tree finds as well
    void test_tree_sets_hold_every_branch_set() {
        struct tree_case {
            std::shared_ptr<const data_structures::game_data> data;
            search_logic::threshold_group tree;
            int weapon_slots;
            int max_negative;
        };
        std::vector<tree_case> cases;
        std::mt19937 random(20261115);
        for (int round = 0; round < 40; round++) {
            const auto data = std::make_shared<const data_structures::game_data>(make_random_game_data(random));
            for (const search_logic::threshold_group& tree : test_trees()) {
                const int weapon_slots = static_cast<int>(random() % 4);
                cases.push_back({data, tree, weapon_slots, std::array{1000, 0, 1}.at(random() % 3)});
            }
        }
        std::atomic<std::size_t> branch_sets = 0;
        std::atomic<std::size_t> six_skill_sets = 0;
        in_parallel(cases.size(), [&](const std::size_t index) {
            const tree_case& one = cases.at(index);
            std::set<set_key> tree_keys;
            for (const data_structures::armor_set& set : search_logic::search::exhaustive_sets(*one.data, search_request(one.tree, hunter_class::blademaster, hunter_sex::male)
                                                                                                              .with_weapon_decoration_slots(one.weapon_slots)
                                                                                                              .with_max_solutions(1000000)
                                                                                                              .with_max_negative_thresholds(one.max_negative))) {
                tree_keys.insert(key_of(set));
            }
            const search_logic::condition_branches condition = search_logic::condition_branches::of(one.tree, *one.data);
            for (const std::vector<std::size_t>& branch : condition.get_branches()) {
                std::vector<std::string> names;
                for (const std::size_t threshold_index : branch) {
                    names.push_back(condition.get_thresholds().at(threshold_index).get_name());
                }
                const std::vector<data_structures::armor_set> sets =
                    search_logic::search::exhaustive_sets(*one.data, search_request(threshold_group::all_of(names), hunter_class::blademaster, hunter_sex::male)
                                                                         .with_weapon_decoration_slots(one.weapon_slots)
                                                                         .with_max_solutions(1000000)
                                                                         .with_max_negative_thresholds(one.max_negative));
                branch_sets += sets.size();
                six_skill_sets += static_cast<std::size_t>(std::ranges::count_if(sets, hits_the_six_skill_limit));
                CHECK(std::ranges::all_of(sets, [&](const data_structures::armor_set& set) { return tree_keys.contains(key_of(set)); }));
            }
        });
        std::cout << "branch sets held by the tree: " << branch_sets << ", past six skills " << six_skill_sets << "\n";
        CHECK(branch_sets >= 1000000);
        CHECK(six_skill_sets > 0);
    }

    // counts what the search tells it, from several workers at once
    class counting_listener : public search_logic::search_listener {
    private:
        std::atomic<std::size_t> found_count = 0;
        std::atomic<std::size_t> unit_calls = 0;
        std::atomic<std::size_t> last_done = 0;
        std::atomic<std::size_t> unit_count = 0;
        const bool stop;

    public:
        explicit counting_listener(const bool stop) : stop(stop) {
        }

        void message(const std::string&) override {
        }

        void found(const data_structures::armor_set&, const std::string&) override {
            found_count++;
        }

        void unit_done(const std::size_t done, const std::size_t count) override {
            unit_calls++;
            if (done == count) {
                last_done = done;
                unit_count = count;
            }
        }

        [[nodiscard]] bool should_stop() const override {
            return stop;
        }

        [[nodiscard]] std::size_t get_found_count() const {
            return found_count;
        }

        [[nodiscard]] std::size_t get_unit_calls() const {
            return unit_calls;
        }

        [[nodiscard]] std::size_t get_last_done() const {
            return last_done;
        }

        [[nodiscard]] std::size_t get_unit_count() const {
            return unit_count;
        }
    };

    // the command line prints through this listener, so its lines are the ones printed before it existed
    void test_console_listener_prints_the_old_lines() {
        std::ostringstream out;
        search_logic::console_listener listener(out);
        listener.message("12 units of (HELMET, PLATE) on 4 workers");
        CHECK(out.str() == "12 units of (HELMET, PLATE) on 4 workers\n");
        const auto helmet = make_piece(1, 1, 50, 0, {});
        const auto rest = make_piece(2, 2, 10, 0, {});
        const data_structures::armor_set set(helmet, rest, rest, rest, rest, 0, TORSO_INC_SKILL);
        std::ostringstream noted;
        search_logic::console_listener noting(noted);
        noting.found(set, "torso inc");
        CHECK(noted.str() == std::to_string(set.get_final_defence()) + "  piece 1 | piece 2 | piece 2 | piece 2 | piece 2  (torso inc)\n");
        std::ostringstream plain;
        search_logic::console_listener plain_listener(plain);
        plain_listener.found(set, "");
        CHECK(plain.str() == std::to_string(set.get_final_defence()) + "  piece 1 | piece 2 | piece 2 | piece 2 | piece 2\n");
        CHECK(!plain_listener.should_stop());
    }

    // counts how often the stream is flushed, the characters themselves are dropped
    class flush_counter : public std::streambuf {
    public:
        int flushes = 0;

    protected:
        int sync() override {
            flushes++;
            return 0;
        }

        int_type overflow(const int_type character) override {
            return traits_type::not_eof(character);
        }
    };

    // a found set shows on the console at once, not when the buffer happens to fill
    void test_console_listener_flushes_every_found_set() {
        flush_counter counter;
        std::ostream out(&counter);
        search_logic::console_listener listener(out);
        const auto helmet = make_piece(1, 1, 50, 0, {});
        const auto rest = make_piece(2, 2, 10, 0, {});
        const data_structures::armor_set set(helmet, rest, rest, rest, rest, 0, TORSO_INC_SKILL);
        listener.found(set, "");
        CHECK(counter.flushes == 1);
        listener.found(set, "torso inc");
        CHECK(counter.flushes == 2);
    }

    // keeps the messages and ignores the rest
    class message_listener : public search_logic::search_listener {
    private:
        mutable std::mutex lock;
        std::vector<std::string> messages;

    public:
        void message(const std::string& line) override {
            const std::lock_guard guard(lock);
            messages.push_back(line);
        }

        void found(const data_structures::armor_set&, const std::string&) override {
        }

        void unit_done(std::size_t, std::size_t) override {
        }

        [[nodiscard]] bool should_stop() const override {
            return false;
        }

        [[nodiscard]] std::vector<std::string> get_messages() const {
            const std::lock_guard guard(lock);
            return messages;
        }
    };

    // a condition of more than a thousand branches is told before the search, with the count
    void test_many_branches_are_told() {
        using search_logic::threshold_group;
        std::map<int, data_structures::skill_with_thresholds> skills = skills_with_defence();
        std::vector<std::string> names;
        for (int skill = 100; skill < 118; skill++) {
            const std::string name = "Skill " + std::to_string(skill);
            skills.emplace(skill, data_structures::skill_with_thresholds(skill, name, {{skill, skill * 10, name + " +1", 10}}));
            names.push_back(name + " +1");
        }
        std::vector<data_structures::armor_piece_record> pieces;
        for (int type_id = 1; type_id <= 5; type_id++) {
            pieces.push_back(make_record(type_id * 100, type_id, 10, 0, {}));
        }
        const data_structures::game_data data(std::move(pieces), {}, std::move(skills));
        const auto two_of_six = [&](const std::size_t first) {
            return threshold_group({names.begin() + static_cast<std::ptrdiff_t>(first), names.begin() + static_cast<std::ptrdiff_t>(first) + 6}, {}, 2);
        };
        const threshold_group three_groups({}, {two_of_six(0), two_of_six(6), two_of_six(12)}, std::nullopt);
        const threshold_group two_groups({}, {two_of_six(0), two_of_six(6)}, std::nullopt);
        CHECK(search_logic::condition_branches::of(three_groups, data).get_branches().size() == 3375);
        CHECK(search_logic::condition_branches::of(two_groups, data).get_branches().size() == 225);
        message_listener three_heard;
        (void)search_logic::search::find_solutions(data, search_request(three_groups, hunter_class::blademaster, hunter_sex::male).with_max_solutions(10), 1, three_heard);
        CHECK(std::ranges::count(three_heard.get_messages(), std::string("3375 skill combinations, the search may be slow.")) == 1);
        message_listener two_heard;
        (void)search_logic::search::find_solutions(data, search_request(two_groups, hunter_class::blademaster, hunter_sex::male).with_max_solutions(10), 1, two_heard);
        CHECK(std::ranges::none_of(two_heard.get_messages(), [](const std::string& line) { return line.find("skill combinations") != std::string::npos; }));
    }

    void test_listener_hears_every_unit_and_set() {
        std::mt19937 random(20261109);
        const data_structures::game_data data = make_random_game_data(random);
        counting_listener listener(false);
        const search_logic::search_result result = search_logic::search::find_solutions(
            data, search_request(threshold_group::all_of({"Guts"}), hunter_class::blademaster, hunter_sex::male).with_weapon_decoration_slots(3).with_max_solutions(20), 2,
            listener);
        CHECK(!result.get_sets().empty());
        CHECK(listener.get_unit_count() > 0);
        CHECK(listener.get_last_done() == listener.get_unit_count());
        CHECK(listener.get_unit_calls() == listener.get_unit_count());
        CHECK(listener.get_found_count() >= result.get_sets().size());
        CHECK(result.is_complete());
    }

    void test_stopped_search_is_not_complete() {
        std::mt19937 random(20261109);
        const data_structures::game_data data = make_random_game_data(random);
        counting_listener listener(true);
        const search_logic::search_result result = search_logic::search::find_solutions(
            data, search_request(threshold_group::all_of({"Guts"}), hunter_class::blademaster, hunter_sex::male).with_weapon_decoration_slots(3).with_max_solutions(20), 2,
            listener);
        CHECK(!result.is_complete());
        CHECK(listener.get_unit_calls() == 0);
    }

    // pieces where every set meets Skill 2 +1 without decorations: helmets and plates by distinct points, waists and leggings of one profile by defence
    data_structures::game_data wide_data(const int helmets, const int plates, const int waists, const int leggings) {
        std::map<int, data_structures::skill_with_thresholds> skills = skills_with_defence();
        skills.emplace(2, data_structures::skill_with_thresholds(2, "Skill 2", {{2, 20, "Skill 2 +1", 10}}));
        std::vector<data_structures::armor_piece_record> pieces;
        for (int index = 0; index < helmets; index++) {
            pieces.push_back(make_record(1000 + index, 1, 50, 0, {{2, 10 + index}}));
        }
        for (int index = 0; index < plates; index++) {
            pieces.push_back(make_record(2000 + index, 2, 50, 0, {{2, index}}));
        }
        pieces.push_back(make_record(3000, 3, 50, 0, {}));
        for (int index = 0; index < waists; index++) {
            pieces.push_back(make_record(4000 + index, 4, 50 + index, 0, {}));
        }
        for (int index = 0; index < leggings; index++) {
            pieces.push_back(make_record(5000 + index, 5, 50 + index, 0, {}));
        }
        return {std::move(pieces), {}, std::move(skills)};
    }

    // the first set throws, the later ones do not
    class throws_once : public search_logic::search_listener {
    private:
        std::atomic<bool> thrown = false;
        std::atomic<std::size_t> unit_calls = 0;
        std::mutex lock;
        std::vector<std::string> messages;

    public:
        void message(const std::string& line) override {
            const std::lock_guard guard(lock);
            messages.push_back(line);
        }

        void found(const data_structures::armor_set&, const std::string&) override {
            if (!thrown.exchange(true)) {
                throw std::runtime_error("listener failed");
            }
        }

        void unit_done(std::size_t, std::size_t) override {
            unit_calls++;
        }

        [[nodiscard]] bool should_stop() const override {
            return false;
        }

        [[nodiscard]] std::size_t get_unit_calls() const {
            return unit_calls;
        }

        // the search tells how it split the work before any unit, also when no worker finishes one
        [[nodiscard]] std::vector<std::string> get_messages() {
            const std::lock_guard guard(lock);
            return messages;
        }
    };

    // the exception of one worker reaches the caller and the other worker ends at its next check, not after every unit
    void test_failed_worker_stops_the_others() {
        const data_structures::game_data data = wide_data(20, 20, 1, 1);
        throws_once listener;
        std::string error;
        try {
            (void)search_logic::search::find_solutions(
                data, search_request(threshold_group::all_of({"Skill 2 +1"}), hunter_class::blademaster, hunter_sex::male).with_max_solutions(1000), 2, listener);
        }
        catch (const std::runtime_error& failed) {
            error = failed.what();
        }
        CHECK(error == "listener failed");
        const std::vector<std::string> messages = listener.get_messages();
        CHECK(messages.size() == 1 && messages.front().starts_with("400 units of "));
        // a preempted thread between the throw and the stop lets the other one finish a few units, without the stop it does about 399
        CHECK(listener.get_unit_calls() < 200);
    }

    // asks for a stop at the first set it hears of, and counts the sets
    class stop_at_first_set : public search_logic::search_listener {
    private:
        std::atomic<std::size_t> found_count = 0;
        std::atomic<std::size_t> unit_calls = 0;

    public:
        void message(const std::string&) override {
        }

        void found(const data_structures::armor_set&, const std::string&) override {
            found_count++;
        }

        void unit_done(std::size_t, std::size_t) override {
            unit_calls++;
        }

        [[nodiscard]] bool should_stop() const override {
            return found_count > 0;
        }

        [[nodiscard]] std::size_t get_found_count() const {
            return found_count;
        }

        [[nodiscard]] std::size_t get_unit_calls() const {
            return unit_calls;
        }
    };

    // one unit, one representative and 400 sets of its members: the stop comes after the first set, not after the group
    void test_stop_ends_a_large_group() {
        const data_structures::game_data data = wide_data(1, 1, 20, 20);
        stop_at_first_set listener;
        const search_logic::search_result result = search_logic::search::find_solutions(
            data, search_request(threshold_group::all_of({"Skill 2 +1"}), hunter_class::blademaster, hunter_sex::male).with_max_solutions(1000), 1, listener);
        CHECK(!result.is_complete());
        CHECK(listener.get_found_count() == 1);
        // the only unit was cut short, so the progress does not count it as done
        CHECK(listener.get_unit_calls() == 0);
    }

    // one member with two ways to fill its two slots (two first jewels, or one of each): the stop comes after the first set, not after every way
    void test_stop_ends_the_sets_of_one_member() {
        std::map<int, data_structures::skill_with_thresholds> skills = skills_with_defence();
        skills.emplace(2, data_structures::skill_with_thresholds(2, "Skill 2", {{2, 20, "Skill 2 +1", 10}}));
        const data_structures::game_data data({make_record(1, 1, 50, 1, {}), make_record(2, 2, 50, 1, {}), make_record(3, 3, 50, 0, {}), make_record(4, 4, 50, 0, {}),
                                               make_record(5, 5, 50, 0, {})},
                                              {data_structures::decoration(1, "First Jewel", 1, {{2, 5}}), data_structures::decoration(2, "Second Jewel", 1, {{2, 5}})}, std::move(skills));
        CHECK(
            search_logic::search::exhaustive_sets(data, search_request(threshold_group::all_of({"Skill 2 +1"}), hunter_class::blademaster, hunter_sex::male).with_max_solutions(10))
                .size() == 2);
        stop_at_first_set listener;
        const search_logic::search_result result = search_logic::search::find_solutions(
            data, search_request(threshold_group::all_of({"Skill 2 +1"}), hunter_class::blademaster, hunter_sex::male).with_max_solutions(10), 1, listener);
        CHECK(!result.is_complete());
        CHECK(listener.get_found_count() == 1);
    }

    // the text of solutions.txt is made from the sets, the same as the search made it before it kept only the sets
    void test_set_texts_are_the_old_text() {
        std::mt19937 random(20261109);
        const data_structures::game_data data = make_random_game_data(random);
        const search_logic::search_result result = tests::printed_search(
            data, search_request(threshold_group::all_of({"Guts"}), hunter_class::blademaster, hunter_sex::male).with_weapon_decoration_slots(3).with_max_solutions(20), 1);
        CHECK(result.get_sets().size() == 20);
        // the lines the search wrote before 2026-11-22, Torso Inc left out
        CHECK(search_logic::skill_point_lines(result.get_sets(), data) == std::vector<std::string>({
                  "Filler 5: 490 (24.500000 per set)", "Guts: 212 (10.600000 per set)", "Filler 9: 200 (10.000000 per set)", "Defense: 193 (9.650000 per set)",
                  "Filler 3: 190 (9.500000 per set)", "Filler 7: 120 (6.000000 per set)", "Recoil: 36 (1.800000 per set)", "Attack: -57 (-2.850000 per set)",
                  "Focus: -141 (-7.050000 per set)"}));
        // the points of Torso Inc are no skill of the statistics
        std::map<int, data_structures::skill_with_thresholds> skills = skills_with_defence();
        skills.emplace(2, data_structures::skill_with_thresholds(2, "Skill 2", {{2, 20, "Skill 2 +1", 10}}));
        const data_structures::game_data torso_inc({make_record(1, 1, 50, 0, {{2, 10}}), make_record(2, 2, 50, 0, {}), make_record(3, 3, 50, 0, {{TORSO_INC_SKILL, 1}}),
                                                    make_record(4, 4, 50, 0, {}), make_record(5, 5, 50, 0, {})}, {}, std::move(skills));
        const search_logic::search_result with_torso_inc =
            tests::printed_search(torso_inc, search_request(threshold_group::all_of({"Skill 2 +1"}), hunter_class::blademaster, hunter_sex::male).with_max_solutions(10), 1);
        CHECK(with_torso_inc.get_sets().size() == 1 && with_torso_inc.get_sets().front().has_torso_inc());
        CHECK(search_logic::skill_point_lines(with_torso_inc.get_sets(), torso_inc) == std::vector<std::string>({"Skill 2: 10 (10.000000 per set)"}));
    }

    // asks for a stop only once the last unit is reported done
    class stop_after_last_unit : public search_logic::search_listener {
    private:
        std::atomic<bool> stop = false;

    public:
        void message(const std::string&) override {
        }

        void found(const data_structures::armor_set&, const std::string&) override {
        }

        void unit_done(const std::size_t done, const std::size_t count) override {
            if (done == count) {
                stop = true;
            }
        }

        [[nodiscard]] bool should_stop() const override {
            return stop;
        }
    };

    // every unit ran to its end, so a stop asked for afterwards leaves nothing out
    void test_stop_after_the_last_unit_keeps_the_result_complete() {
        std::mt19937 random(20261109);
        const data_structures::game_data data = make_random_game_data(random);
        const auto expected = search_logic::set_texts(
            tests::printed_search(
                data, search_request(threshold_group::all_of({"Guts"}), hunter_class::blademaster, hunter_sex::male).with_weapon_decoration_slots(3).with_max_solutions(20), 1)
                .get_sets(),
            data);
        CHECK(!expected.empty());
        for (const std::size_t threads : {std::size_t(1), std::size_t(4)}) {
            stop_after_last_unit listener;
            const search_logic::search_result result = search_logic::search::find_solutions(
                data, search_request(threshold_group::all_of({"Guts"}), hunter_class::blademaster, hunter_sex::male).with_weapon_decoration_slots(3).with_max_solutions(20),
                threads, listener);
            CHECK(result.is_complete());
            CHECK(search_logic::set_texts(result.get_sets(), data) == expected);
        }
    }

    // the seven upgrade classes as the game holds them
    std::array<game::upgrade_class, 7> upgrade_classes() {
        return {{
            {0.04f, 50.0f, 223, 1}, {0.06f, 80.0f, 224, 1}, {0.08f, 100.0f, 225, 1}, {0.1f, 500.0f, 226, 1},
            {0.1f, 1000.0f, 227, 1}, {0.1f, 1500.0f, 228, 1}, {0.1f, 2000.0f, 228, 1},
        }};
    }

    void test_upgrade_steps_of_leather_helm() {
        const std::vector<game::upgrade_step> steps = game::upgrade_steps(300, {6, 11, 14, 14, 19, 19, 28}, upgrade_classes());
        CHECK(steps.size() == 27);
        CHECK(steps.at(0).level == 1 && steps.at(0).price == 62 && steps.at(0).item_index == 223 && !steps.at(0).extended);
        CHECK(steps.at(5).level == 6 && steps.at(5).price == 98 && steps.at(5).item_index == 224);
        CHECK(steps.at(10).level == 11 && steps.at(10).price == 124 && steps.at(10).item_index == 225);
        CHECK(steps.at(13).level == 14 && steps.at(13).price == 1030 && steps.at(13).item_index == 227);
        CHECK(steps.at(17).level == 18 && !steps.at(17).extended);
        CHECK(steps.at(18).level == 19 && steps.at(18).price == 2030 && steps.at(18).item_index == 228 && steps.at(18).extended);
        CHECK(steps.at(26).level == 27 && steps.at(26).extended);
    }

    void test_upgrade_steps_of_monoblos_mail() {
        const std::vector<game::upgrade_step> steps = game::upgrade_steps(9800, {6, 11, 13, 13, 22, 22, 36}, upgrade_classes());
        CHECK(steps.at(0).price == 442);
        CHECK(steps.at(8).level == 9 && steps.at(8).price == 668 && steps.at(8).item_index == 224);
    }

    void test_upgrade_steps_without_extension() {
        // p6 not above p5 adds no step
        CHECK(game::upgrade_steps(1500, {6, 11, 16, 16, 22, 22, 22}, upgrade_classes()).size() == 21);
        CHECK(game::upgrade_steps(1500, {0, 0, 0, 0, 0, 0, 0}, upgrade_classes()).empty());
    }

    void test_upgrade_steps_reject_falling_thresholds() {
        CHECK(throws([] { (void) game::upgrade_steps(300, {6, 5, 14, 14, 19, 19, 28}, upgrade_classes()); }));
        // the game never has p6 below p5, so such a record is not understood
        CHECK(throws([] { (void) game::upgrade_steps(1500, {6, 11, 16, 16, 22, 22, 10}, upgrade_classes()); }));
    }

    void test_upgrade_steps_reject_impossible_price() {
        std::array<game::upgrade_class, 7> huge = upgrade_classes();
        huge.at(0).base = 5e9f;
        CHECK(throws([&] { (void) game::upgrade_steps(300, {6, 11, 14, 14, 19, 19, 28}, huge); }));
        std::array<game::upgrade_class, 7> not_a_number = upgrade_classes();
        not_a_number.at(1).factor = std::numeric_limits<float>::quiet_NaN();
        CHECK(throws([&] { (void) game::upgrade_steps(300, {6, 11, 14, 14, 19, 19, 28}, not_a_number); }));
        std::array<game::upgrade_class, 7> negative = upgrade_classes();
        negative.at(0).base = -100.0f;
        CHECK(throws([&] { (void) game::upgrade_steps(300, {6, 11, 14, 14, 19, 19, 28}, negative); }));
    }

    // the game converts the float sum to an unsigned price, sums from 2^31 on keep their top bit
    void test_upgrade_steps_keep_prices_above_two_to_the_31() {
        std::array<game::upgrade_class, 7> plain = upgrade_classes();
        plain.at(0) = {1.0f, 0.0f, 223, 1};
        const std::vector<game::upgrade_step> steps = game::upgrade_steps(3000000000u, {2, 2, 2, 2, 2, 2, 2}, plain);
        CHECK(steps.size() == 1 && steps.at(0).price == 3000000000u);
    }


    // the smallest game the model builds from: one helmet and one weapon, Torso Inc as the only skill
    game::data small_game() {
        game::data game;
        game.item_names = {"", "Iron Ore", "Machalite Ore", "Earth Crystal"};
        game.skill_names = {"", "Torso Inc"};
        game.pieces.push_back({game::piece_type::helmet, 0, "Leather Helm", 2, 0, 1, 0, 0, 0, 0, 0, true, true, true, true, {}, 300, {{1, 62, 2, 1, false}, {2, 62, 2, 1, true}}});
        game.weapons.push_back({false, 1, "Buster Sword", 1, 1000, 384, 0, 0});
        game.piece_recipes.push_back({game::piece_type::helmet, 0, {{1, 2, true}, {3, 1}}});
        game.weapon_recipes.push_back({false, 1, {{1, 3, true}}});
        game.quests = {{10104, "First Quest"}, {10302, "Second Quest"}, {10501, "Third Quest"}};
        game.item_looks = {{0, 0}, {13, 0xFFFFFF}, {13, 0x73CB8D}, {27, 0x5A8CFF}};
        game.item_descriptions = {"", "Common ore.", "", "Bright stone."};
        game.item_records = {{}, {1, 99, 200, 20}, {4, 99, 0, 180}, {2, 99, 0, 60, 60}};
        game.save.decode_table = std::string(256, 't');
        game.save.japan = {std::string(16, 'j'), std::string(20, 's')};
        game.save.western = {std::string(16, 'w'), std::string(20, 'z')};
        return game;
    }

    // the message the model stops with, empty when it builds
    std::string model_error(const game::data& game) {
        try {
            (void) model::build(game);
            return "";
        }
        catch (const std::exception& error) {
            return error.what();
        }
    }

    void test_model_rejects_recipe_of_unknown_piece() {
        CHECK(model_error(small_game()).empty());
        game::data game = small_game();
        game.piece_recipes.push_back({game::piece_type::helmet, 7, {{2, 1, true}}});
        // a recipe that would vanish has to stop the import, a note line is easy to miss
        CHECK(model_error(game).find("no piece") != std::string::npos);
    }

    // the literals of one column of a model table, row by row
    std::vector<std::string> column_of(const model::database& database, const std::string& table_name, const std::string& column) {
        const model::table& table = database.find(table_name);
        const auto at = std::ranges::find(table.columns, column);
        if (at == table.columns.end()) {
            return {};
        }
        const auto index = static_cast<std::size_t>(at - table.columns.begin());
        std::vector<std::string> out;
        for (const auto& row : table.rows) {
            out.push_back(row.at(index).literal());
        }
        return out;
    }

    void test_model_writes_armor_upgrades() {
        const model::database database = model::build(small_game());
        CHECK(column_of(database, "ARMOR_PIECES", "PRICE") == std::vector<std::string>{"300"});
        CHECK(column_of(database, "ARMOR_UPGRADES", "LEVEL") == (std::vector<std::string>{"1", "2"}));
        CHECK(column_of(database, "ARMOR_UPGRADES", "ARMOR_PIECE_ID") == (std::vector<std::string>{"1", "1"}));
        CHECK(column_of(database, "ARMOR_UPGRADES", "PRICE") == (std::vector<std::string>{"62", "62"}));
        CHECK(column_of(database, "ARMOR_UPGRADES", "ITEM_ID") == (std::vector<std::string>{"2", "2"}));
        CHECK(column_of(database, "ARMOR_UPGRADES", "AMOUNT") == (std::vector<std::string>{"1", "1"}));
        CHECK(column_of(database, "ARMOR_UPGRADES", "EXTENDED") == (std::vector<std::string>{"false", "true"}));
    }

    void model_has_game_indexes() {
        game::data game = small_game();
        // the second record of the same name, as the Guild Guard pieces have one per gender
        game.pieces.push_back(game.pieces.at(0));
        game.pieces.back().index = 1;
        game.pieces.back().box_order = 7;
        game.weapons.at(0).box_order = 65;
        const model::database database = model::build(game);
        CHECK(column_of(database, "ARMOR_GAME_INDEXES", "BOX_ORDER") == (std::vector<std::string>{"0", "7"}));
        CHECK(column_of(database, "WEAPON", "BOX_ORDER") == std::vector<std::string>{"65"});
        CHECK(column_of(database, "ARMOR_PIECES", "ID") == std::vector<std::string>{"1"});
        CHECK(column_of(database, "ARMOR_GAME_INDEXES", "TYPE") == (std::vector<std::string>{"1", "1"}));
        CHECK(column_of(database, "ARMOR_GAME_INDEXES", "GAME_INDEX") == (std::vector<std::string>{"0", "1"}));
        CHECK(column_of(database, "ARMOR_GAME_INDEXES", "ARMOR_PIECE_ID") == (std::vector<std::string>{"1", "1"}));
        CHECK(column_of(database, "ITEM", "ICON") == (std::vector<std::string>{"13", "13", "27"}));
        CHECK(column_of(database, "ITEM", "COLOR") == (std::vector<std::string>{std::to_string(0xFFFFFF), std::to_string(0x73CB8D), std::to_string(0x5A8CFF)}));
        CHECK(column_of(database, "SAVE_KEYS", "REGION") == (std::vector<std::string>{"'japan'", "'western'"}));
        CHECK(column_of(database, "SAVE_KEYS", "PSP_KEY") == (std::vector<std::string>{model::value::blob(std::string(16, 'j')).literal(), model::value::blob(std::string(16, 'w')).literal()}));
        CHECK(column_of(database, "SAVE_CIPHER", "DECODE_TABLE") == std::vector<std::string>{model::value::blob(std::string(256, 't')).literal()});
        CHECK(column_of(database, "SAVE_CIPHER", "MULTIPLIER_LOW").size() == 1);
        game::data unlooked = small_game();
        unlooked.item_looks.pop_back();
        CHECK(!model_error(unlooked).empty());
    }

    void model_writes_decoration_prices() {
        game::data game = small_game();
        game.decorations.push_back({3, "Earth Crystal", 2, 0x73CB8D, {{1, 1}}, 750});
        const model::database database = model::build(game);
        CHECK(column_of(database, "DECORATIONS", "PRICE") == std::vector<std::string>{"750"});
    }

    void descriptions_lose_the_lines_and_colours_of_the_game() {
        CHECK(game::plain_description("Beautiful Light Bowgun. \nStopping power due to ~C03Pellet\nS Lv1~C00 with ~C03Rapid Fire~C00.") ==
              "Beautiful Light Bowgun. Stopping power due to Pellet S Lv1 with Rapid Fire.");
        CHECK(game::plain_description("Admirable all-\npurpose weapon. ") == "Admirable all-purpose weapon.");
        CHECK(game::plain_description("Dummy").empty());
        CHECK(game::plain_description("none").empty());
        CHECK(throws([] { (void) game::plain_description("Press ~B01."); }));
    }

    void model_writes_descriptions_and_combinations() {
        game::data game = small_game();
        game.pieces.at(0).description = "Made of leather.";
        game.weapons.at(0).description = "For beginners.";
        game.decorations.push_back({3, "Earth Crystal", 2, 0x73CB8D, {{1, 1}}, 750});
        game.combinations = {{1, 2, 3, 85, 2, 4, false}, {2, 3, 1, 100, 1, 1, true}};
        const model::database database = model::build(game);
        CHECK(column_of(database, "ITEM", "DESCRIPTION") == (std::vector<std::string>{"'Common ore.'", "''", "'Bright stone.'"}));
        CHECK(column_of(database, "ARMOR_PIECES", "DESCRIPTION") == std::vector<std::string>{"'Made of leather.'"});
        CHECK(column_of(database, "WEAPON", "DESCRIPTION") == std::vector<std::string>{"'For beginners.'"});
        CHECK(column_of(database, "DECORATIONS", "ITEM_ID") == std::vector<std::string>{"3"});
        CHECK(column_of(database, "COMBINATION", "FIRST_ID") == (std::vector<std::string>{"1", "2"}));
        CHECK(column_of(database, "COMBINATION", "SECOND_ID") == (std::vector<std::string>{"2", "3"}));
        CHECK(column_of(database, "COMBINATION", "RESULT_ID") == (std::vector<std::string>{"3", "1"}));
        CHECK(column_of(database, "COMBINATION", "CHANCE") == (std::vector<std::string>{"85", "100"}));
        CHECK(column_of(database, "COMBINATION", "LEAST") == (std::vector<std::string>{"2", "1"}));
        CHECK(column_of(database, "COMBINATION", "MOST") == (std::vector<std::string>{"4", "1"}));
        CHECK(column_of(database, "COMBINATION", "ALCHEMY") == (std::vector<std::string>{"false", "true"}));
        game::data untold = small_game();
        untold.item_descriptions.pop_back();
        CHECK(!model_error(untold).empty());
        game::data unpriced = small_game();
        unpriced.item_records.pop_back();
        CHECK(!model_error(unpriced).empty());
        CHECK(column_of(database, "ITEM", "RARITY") == (std::vector<std::string>{"1", "4", "2"}));
        CHECK(column_of(database, "ITEM", "CARRY") == (std::vector<std::string>{"99", "99", "99"}));
        CHECK(column_of(database, "ITEM", "PRICE") == (std::vector<std::string>{"200", "0", "0"}));
        CHECK(column_of(database, "ITEM", "SELL_PRICE") == (std::vector<std::string>{"20", "180", "60"}));
        CHECK(column_of(database, "ITEM", "POKKE_POINTS") == (std::vector<std::string>{"0", "0", "60"}));
    }

    void test_model_rejects_upgrade_with_unknown_item() {
        game::data game = small_game();
        game.pieces.at(0).upgrades.at(1).item_index = 9;
        CHECK(model_error(game).find("Leather Helm") != std::string::npos);
    }

    void put_u32(std::string& bytes, const std::size_t at, const std::uint32_t value) {
        for (std::size_t index = 0; index < 4; index++) {
            bytes.at(at + index) = static_cast<char>((value >> (8 * index)) & 0xFF);
        }
    }

    // a module loaded at 0x1000 with the pointer table at 16 and four lists from 64 on
    std::string felyne_module() {
        std::string module(256, '\0');
        const std::vector<std::vector<std::pair<int, int>>> lists = {{{5, 28}, {6, 3}}, {{1, 252}}, {}, {{0, 7}, {4, 9}, {2, 1}}};
        std::size_t at = 64;
        for (std::size_t stage = 0; stage < lists.size(); stage++) {
            put_u32(module, 16 + stage * 4, static_cast<std::uint32_t>(0x1000 + at));
            for (const auto& [type, index] : lists.at(stage)) {
                put_u32(module, at, static_cast<std::uint32_t>(type) | (static_cast<std::uint32_t>(index) << 16));
                at += 4;
            }
            put_u32(module, at, 0xFFFF);
            at += 4;
        }
        return module;
    }

    void test_felyne_lists_read_until_the_end_mark() {
        const std::vector<std::vector<game::shop_entry>> lists = game::felyne_lists(felyne_module(), 16, 0x1000);
        CHECK(lists.size() == 4);
        CHECK(lists.at(0).size() == 2 && lists.at(1).size() == 1 && lists.at(2).empty() && lists.at(3).size() == 3);
        CHECK(lists.at(0).at(0).game_type == 5 && lists.at(0).at(0).game_index == 28);
        CHECK(lists.at(1).at(0).game_type == 1 && lists.at(1).at(0).game_index == 252);
        CHECK(lists.at(3).at(2).game_type == 2 && lists.at(3).at(2).game_index == 1);
    }

    // an overlay header: MWo3, the load address at +8 and the file name with its terminating zero at +32
    std::string overlay_header(const std::string& magic, const std::uint32_t load_address, const std::string& name) {
        std::string module(64, '\0');
        module.replace(0, 4, magic);
        put_u32(module, 8, load_address);
        module.replace(32, name.size(), name);
        return module;
    }

    void test_is_overlay_checks_magic_address_and_name() {
        CHECK(game::is_overlay(overlay_header("MWo3", 0x09A5A580, "lobby_task.ovl"), "lobby_task.ovl", 0x09A5A580));
        CHECK(!game::is_overlay(overlay_header("MWo4", 0x09A5A580, "lobby_task.ovl"), "lobby_task.ovl", 0x09A5A580));
        CHECK(!game::is_overlay(overlay_header("MWo3", 0x09C14280, "lobby_task.ovl"), "lobby_task.ovl", 0x09A5A580));
        CHECK(!game::is_overlay(overlay_header("MWo3", 0x09A5A580, "game_task.ovl"), "lobby_task.ovl", 0x09A5A580));
        // a longer name that only starts with the expected one
        CHECK(!game::is_overlay(overlay_header("MWo3", 0x09A5A580, "lobby_task.ovlx"), "lobby_task.ovl", 0x09A5A580));
        // too short to hold the name
        CHECK(!game::is_overlay(overlay_header("MWo3", 0x09A5A580, "lobby_task.ovl").substr(0, 40), "lobby_task.ovl", 0x09A5A580));
        CHECK(!game::is_overlay("MWo3", "lobby_task.ovl", 0x09A5A580));
    }

    // a table of draws at 16: item, kind, padding, the weapons of 5, 25 and 70 percent
    std::string draw_module(const std::vector<std::array<int, 5>>& draws, const std::size_t size) {
        std::string module(size, '\0');
        std::size_t at = 16;
        for (const std::array<int, 5>& draw : draws) {
            for (const int value : draw) {
                module.at(at) = static_cast<char>(value & 0xFF);
                module.at(at + 1) = static_cast<char>(value >> 8);
                at += 2;
            }
        }
        return module;
    }

    void test_weapon_draws_read_until_the_zero_item() {
        const std::vector<game::weapon_draw> draws = game::weapon_draws(draw_module({{820, 5, 44, 18, 3}, {819, 6, 32, 71, 5}}, 64), 16);
        CHECK(draws.size() == 2);
        CHECK(draws.at(0).item_index == 820 && !draws.at(0).ranged && draws.at(0).weapons == (std::array<int, 3>{44, 18, 3}));
        CHECK(draws.at(1).item_index == 819 && draws.at(1).ranged && draws.at(1).weapons == (std::array<int, 3>{32, 71, 5}));
    }

    void test_weapon_draws_reject_a_broken_table() {
        // a kind that is no weapon, an empty weapon, a table without its end
        CHECK(throws([] { (void) game::weapon_draws(draw_module({{820, 4, 44, 18, 3}}, 64), 16); }));
        CHECK(throws([] { (void) game::weapon_draws(draw_module({{820, 5, 44, 0, 3}}, 64), 16); }));
        CHECK(throws([] { (void) game::weapon_draws(draw_module({{820, 5, 44, 18, 3}}, 26), 16); }));
    }

    // one stone, Iron Ore, that gives any of three weapons
    game::data drawing_game() {
        game::data game = small_game();
        for (const int index : {2, 3}) {
            game::weapon more = game.weapons.front();
            more.index = index;
            more.name = "Drawn " + std::to_string(index);
            game.weapons.push_back(more);
        }
        game.stone_recipes.push_back({false, {{1, 1, true}}, game::recipe_rule::keys});
        game.weapon_draws.push_back({1, false, {3, 2, 1}});
        return game;
    }

    void test_model_writes_weapon_draws() {
        const model::database database = model::build(drawing_game());
        CHECK(column_of(database, "WEAPON_DRAWS", "WEAPON_ID") == (std::vector<std::string>{"3", "2", "1"}));
        CHECK(column_of(database, "WEAPON_DRAWS", "ITEM_ID") == (std::vector<std::string>{"1", "1", "1"}));
        CHECK(column_of(database, "WEAPON_DRAWS", "AMOUNT") == (std::vector<std::string>{"1", "1", "1"}));
        CHECK(column_of(database, "WEAPON_DRAWS", "CHANCE") == (std::vector<std::string>{"5", "25", "70"}));
    }

    void test_model_rejects_draws_that_do_not_fit() {
        game::data no_draw = drawing_game();
        no_draw.weapon_draws.clear();
        CHECK(!model_error(no_draw).empty());
        game::data no_recipe = drawing_game();
        no_recipe.stone_recipes.clear();
        CHECK(!model_error(no_recipe).empty());
        game::data unknown = drawing_game();
        unknown.weapon_draws.front().weapons.at(1) = 99;
        CHECK(!model_error(unknown).empty());
        game::data twice = drawing_game();
        twice.weapon_draws.front().weapons.at(1) = 3;
        CHECK(!model_error(twice).empty());
        CHECK(model_error(drawing_game()).empty());
    }

    void test_felyne_lists_reject_pointer_outside_module() {
        std::string module = felyne_module();
        put_u32(module, 20, 0x1000 + 300);
        CHECK(throws([&] { (void) game::felyne_lists(module, 16, 0x1000); }));
        put_u32(module, 20, 0x0800);
        CHECK(throws([&] { (void) game::felyne_lists(module, 16, 0x1000); }));
        // a list that runs off the end without its end mark
        std::string unterminated = felyne_module();
        put_u32(unterminated, 28, 0x1000 + 252);
        put_u32(unterminated, 252, 0x00070000);
        CHECK(throws([&] { (void) game::felyne_lists(unterminated, 16, 0x1000); }));
    }

    void test_model_writes_felyne_offers() {
        game::data game = small_game();
        game.felyne_pieces.push_back({game::piece_type::helmet, 0, 0, false});
        game.felyne_pieces.push_back({game::piece_type::helmet, 0, 3, true});
        game.felyne_weapons.push_back({false, 1, 2});
        const model::database database = model::build(game);
        CHECK(column_of(database, "FELYNE_ARMOR", "ARMOR_PIECE_ID") == (std::vector<std::string>{"1", "1"}));
        CHECK(column_of(database, "FELYNE_ARMOR", "STAGE") == (std::vector<std::string>{"0", "3"}));
        CHECK(column_of(database, "FELYNE_ARMOR", "FEMALE") == (std::vector<std::string>{"false", "true"}));
        CHECK(column_of(database, "FELYNE_WEAPONS", "WEAPON_ID") == std::vector<std::string>{"1"});
        CHECK(column_of(database, "FELYNE_WEAPONS", "STAGE") == std::vector<std::string>{"2"});
        game.felyne_weapons.push_back({true, 1, 0});
        CHECK(!model_error(game).empty());
    }

    void test_model_writes_weapon_class() {
        game::data game = small_game();
        game.weapons.push_back({true, 1, "Bone Shooter", 1, 1400, 130, 0, 1});
        const model::database database = model::build(game);
        CHECK(column_of(database, "WEAPON", "CLASS") == (std::vector<std::string>{"0", "1"}));
    }

    // a blade weapon has a class of blades, a ranged one a class of bows and bowguns, anything else stops the import
    void test_model_rejects_wrong_weapon_class() {
        for (const int wrong : {1, 5, 10, 11, -1}) {
            game::data game = small_game();
            game.weapons.at(0).weapon_class = wrong;
            CHECK(model_error(game).find("Buster Sword") != std::string::npos);
        }
        for (const int wrong : {0, 7, 11}) {
            game::data game = small_game();
            game.weapons.push_back({true, 1, "Hunter's Bow I", 1, 1000, 100, 0, wrong});
            CHECK(model_error(game).find("Hunter's Bow I") != std::string::npos);
        }
    }

    // bowguns are refitted, not upgraded along the tree, so an upgrade with one is a misread
    void test_model_rejects_upgrade_with_bowgun() {
        game::data game = small_game();
        game.weapons.push_back({true, 1, "Hunter's Bow I", 1, 1000, 100, 0, 10});
        game.weapons.push_back({true, 2, "Hunter's Bow II", 1, 2000, 120, 0, 10});
        game.weapon_upgrades.push_back({true, 1, {}, {2}});
        CHECK(model_error(game).empty());
        game.weapons.push_back({true, 3, "Shooter's Barrel", 1, 900, 100, 0, 5});
        game.weapon_upgrades.at(0).children.push_back(3);
        CHECK(model_error(game).find("Shooter's Barrel") != std::string::npos);
        game.weapon_upgrades.at(0).children.pop_back();
        game.weapon_upgrades.push_back({true, 3, {}, {1}});
        CHECK(model_error(game).find("Shooter's Barrel") != std::string::npos);
    }

    // a TMH0.14 file with the images in the order given, every pixel block and palette as the game lays them out
    struct tmh_part {
        int format;
        int width;
        int height;
        std::string pixels; // in file order
        std::vector<std::array<unsigned char, 4>> palette;
    };

    void put_u16(std::string& out, const std::uint16_t value) {
        out.push_back(static_cast<char>(value & 0xFF));
        out.push_back(static_cast<char>(value >> 8));
    }

    void put_u32(std::string& out, const std::uint32_t value) {
        put_u16(out, static_cast<std::uint16_t>(value & 0xFFFF));
        put_u16(out, static_cast<std::uint16_t>(value >> 16));
    }

    std::string tmh_file(const std::vector<tmh_part>& parts) {
        std::string out = ".TMH0.14";
        put_u32(out, static_cast<std::uint32_t>(parts.size()));
        put_u32(out, 0);
        for (const tmh_part& part : parts) {
            put_u32(out, static_cast<std::uint32_t>(16 + 16 + part.pixels.size() + 16 + 4 * part.palette.size()));
            put_u32(out, 0);
            put_u32(out, 1);
            put_u32(out, 1);
            put_u32(out, static_cast<std::uint32_t>(16 + part.pixels.size()));
            put_u32(out, 1);
            put_u32(out, static_cast<std::uint32_t>(part.format));
            put_u16(out, static_cast<std::uint16_t>(part.width));
            put_u16(out, static_cast<std::uint16_t>(part.height));
            out += part.pixels;
            put_u32(out, static_cast<std::uint32_t>(16 + 4 * part.palette.size()));
            put_u32(out, 2);
            put_u32(out, 3);
            put_u16(out, static_cast<std::uint16_t>(part.palette.size()));
            put_u16(out, 0);
            for (const auto& colour : part.palette) {
                out.append(reinterpret_cast<const char*>(colour.data()), 4);
            }
        }
        return out;
    }

    std::vector<std::array<unsigned char, 4>> counting_palette(const int size) {
        std::vector<std::array<unsigned char, 4>> palette;
        for (int index = 0; index < size; index++) {
            palette.push_back({static_cast<unsigned char>(index), static_cast<unsigned char>(255 - index), 7, static_cast<unsigned char>(index % 3 == 0 ? 0 : 255)});
        }
        return palette;
    }

    std::array<unsigned char, 4> pixel_at(const game::rgba_image& image, const int x, const int y) {
        const std::size_t at = 4 * (static_cast<std::size_t>(y) * static_cast<std::size_t>(image.width) + static_cast<std::size_t>(x));
        return {static_cast<unsigned char>(image.pixels.at(at)), static_cast<unsigned char>(image.pixels.at(at + 1)), static_cast<unsigned char>(image.pixels.at(at + 2)),
                static_cast<unsigned char>(image.pixels.at(at + 3))};
    }

    void test_tmh_reads_index8_swizzled() {
        // two blocks of 16 bytes and 8 rows, the stream holds its own position
        std::string stream;
        for (int index = 0; index < 256; index++) {
            stream.push_back(static_cast<char>(index));
        }
        const std::vector<std::array<unsigned char, 4>> palette = counting_palette(256);
        const std::vector<game::rgba_image> images = game::tmh_images(tmh_file({{5, 32, 8, stream, palette}}));
        CHECK(images.size() == 1);
        CHECK(images.at(0).width == 32 && images.at(0).height == 8);
        CHECK(images.at(0).pixels.size() == 32 * 8 * 4);
        // x 17 is byte 1 of the second block, row 3 of it
        CHECK(pixel_at(images.at(0), 17, 3) == palette.at(128 + 3 * 16 + 1));
        CHECK(pixel_at(images.at(0), 2, 5) == palette.at(5 * 16 + 2));
        // index 0 has alpha 0, which stays
        CHECK(pixel_at(images.at(0), 0, 0) == palette.at(0));
    }

    void test_tmh_reads_index4() {
        std::string stream(16 * 8, '\0');
        stream.at(0) = static_cast<char>(0x5A);
        const std::vector<std::array<unsigned char, 4>> palette = counting_palette(16);
        const std::vector<game::rgba_image> images = game::tmh_images(tmh_file({{4, 32, 8, stream, palette}, {5, 16, 8, std::string(128, '\x02'), counting_palette(256)}}));
        CHECK(images.size() == 2);
        // the low half of a byte is the left pixel
        CHECK(pixel_at(images.at(0), 0, 0) == palette.at(0xA));
        CHECK(pixel_at(images.at(0), 1, 0) == palette.at(0x5));
        CHECK(pixel_at(images.at(1), 15, 7) == counting_palette(256).at(2));
    }

    void test_tmh_rejects_other_files() {
        const std::string good = tmh_file({{5, 16, 8, std::string(128, '\0'), counting_palette(256)}});
        CHECK(!throws([&] { (void) game::tmh_images(good); }));
        std::string magic = good;
        magic.at(1) = 'X';
        CHECK(throws([&] { (void) game::tmh_images(magic); }));
        CHECK(throws([&] { (void) game::tmh_images(tmh_file({{3, 16, 8, std::string(512, '\0'), counting_palette(256)}})); }));
        CHECK(throws([&] { (void) game::tmh_images(good.substr(0, good.size() - 8)); }));
        // the swizzle needs whole blocks
        CHECK(throws([&] { (void) game::tmh_images(tmh_file({{5, 8, 8, std::string(64, '\0'), counting_palette(256)}})); }));
    }

    // an EBOOT of zeros with what read_icons and decoration_colour read, at the game's addresses
    class fake_eboot {
    private:
        static constexpr std::uint32_t BASE = 0x08801A4C;

    public:
        std::string bytes = std::string(0x0899A238 - BASE + 0x18 * 1200, '\0');

        void u8(const std::uint32_t address, const unsigned char value) {
            bytes.at(address - BASE) = static_cast<char>(value);
        }

        void u16(const std::uint32_t address, const std::uint16_t value) {
            u8(address, static_cast<unsigned char>(value & 0xFF));
            u8(address + 1, static_cast<unsigned char>(value >> 8));
        }

        void sprite(const int id, const int x, const int y, const int size, const std::uint16_t flag, const std::uint16_t page = 11) {
            const std::uint32_t at = 0x089366F0 + 12 * static_cast<std::uint32_t>(id);
            for (const auto& [offset, value] : std::vector<std::pair<int, std::uint16_t>>{
                     {0, static_cast<std::uint16_t>(x)}, {2, static_cast<std::uint16_t>(y)}, {4, static_cast<std::uint16_t>(size)}, {6, static_cast<std::uint16_t>(size)}, {8, flag}, {10, page}}) {
                u16(at + static_cast<std::uint32_t>(offset), value);
            }
        }

        // the game's sprite numbers, every large one at 0, 0 of the first image and every small one at 0, 24, but the large class 7 at 24, 0 of the second
        fake_eboot() {
            const std::array<std::uint16_t, 11> large_weapons = {0x72, 0x76, 0x75, 0x74, 0x73, 0x78, 0x77, 0x187, 0x188, 0x189, 0x18A};
            const std::array<std::uint16_t, 11> small_weapons = {0xE2, 0xE6, 0xE5, 0xE4, 0xE3, 0xE8, 0xE7, 0x18B, 0x18C, 0x18D, 0x18E};
            for (std::size_t kind = 0; kind < 11; kind++) {
                u16(0x089383C8 + 2 * static_cast<std::uint32_t>(kind), large_weapons.at(kind));
                u16(0x089383C8 + 22 + 2 * static_cast<std::uint32_t>(kind), small_weapons.at(kind));
                sprite(large_weapons.at(kind), kind == 7 ? 24 : 0, 0, 24, kind == 7 ? 0x8001 : 0x8000);
                sprite(small_weapons.at(kind), 0, 24, 16, 0x8000);
            }
            const std::array<unsigned char, 5> large_armor = {0x7D, 0x79, 0x7A, 0x7B, 0x7C};
            const std::array<unsigned char, 5> small_armor = {0xED, 0xE9, 0xEA, 0xEB, 0xEC};
            for (std::size_t kind = 0; kind < 5; kind++) {
                u8(0x089383F4 + static_cast<std::uint32_t>(kind), large_armor.at(kind));
                u8(0x089383F9 + static_cast<std::uint32_t>(kind), small_armor.at(kind));
                sprite(large_armor.at(kind), 0, 0, 24, 0x8000);
                sprite(small_armor.at(kind), 0, 24, 16, 0x8000);
            }
            sprite(0x71, 0, 0, 24, 0x8000);
            sprite(0xE1, 0, 24, 16, 0x8000);
            u16(0x08938014 + 2 * 43, 0x191);
            u16(0x08938014 + 0x70 + 2 * 43, 0x199);
            sprite(0x191, 0, 0, 24, 0x8000);
            sprite(0x199, 0, 24, 16, 0x8000);
        }
    };

    // a sheet whose pixel at x, y is x, y, image number, 255
    std::vector<game::rgba_image> marked_sheet() {
        std::vector<game::rgba_image> sheet;
        for (int number = 0; number < 2; number++) {
            game::rgba_image image{64, 64, {}};
            for (int y = 0; y < 64; y++) {
                for (int x = 0; x < 64; x++) {
                    image.pixels += std::string{static_cast<char>(x), static_cast<char>(y), static_cast<char>(number), static_cast<char>(255)};
                }
            }
            sheet.push_back(std::move(image));
        }
        return sheet;
    }

    void test_icons_cut_from_sprites() {
        const fake_eboot eboot;
        const std::vector<game::icon> icons = game::read_icons(eboot.bytes, marked_sheet());
        CHECK(icons.size() == 36);
        std::set<std::pair<std::string, int>> names;
        for (const game::icon& icon : icons) {
            names.insert({icon.name, icon.size});
            CHECK(icon.image.width == icon.size && icon.image.height == icon.size);
            CHECK(icon.image.pixels.size() == static_cast<std::size_t>(icon.size * icon.size * 4));
        }
        std::vector<std::string> expected = {"helmet", "plate", "gauntlets", "waist", "leggings", "no_weapon", "decoration"};
        for (int kind = 0; kind <= 10; kind++) {
            expected.push_back("weapon_" + std::to_string(kind));
        }
        for (const std::string& name : expected) {
            CHECK(names.contains({name, 24}) && names.contains({name, 16}));
        }
        const auto find = [&](const std::string& name, const int size) {
            return *std::ranges::find_if(icons, [&](const game::icon& icon) { return icon.name == name && icon.size == size; });
        };
        CHECK((pixel_at(find("weapon_7", 24).image, 0, 0) == std::array<unsigned char, 4>{24, 0, 1, 255}));
        CHECK((pixel_at(find("helmet", 24).image, 23, 23) == std::array<unsigned char, 4>{23, 23, 0, 255}));
        CHECK((pixel_at(find("decoration", 16).image, 0, 0) == std::array<unsigned char, 4>{0, 24, 0, 255}));
        fake_eboot outside;
        outside.sprite(0x79, 48, 0, 24, 0x8000);
        CHECK(throws([&] { (void) game::read_icons(outside.bytes, marked_sheet()); }));
        fake_eboot other_page;
        other_page.sprite(0x79, 0, 0, 24, 0x8000, 10);
        CHECK(throws([&] { (void) game::read_icons(other_page.bytes, marked_sheet()); }));
    }

    void test_decoration_colour_from_item_record() {
        fake_eboot eboot;
        // item 948 has icon 43 and colour 4, colour 4 is 255, 211, 93
        eboot.u8(0x0899A238 + 948 * 0x18 + 5, 43);
        eboot.u8(0x0899A238 + 948 * 0x18 + 6, 4);
        eboot.u8(0x08937FA4 + 4 * 4, 255);
        eboot.u8(0x08937FA4 + 4 * 4 + 1, 211);
        eboot.u8(0x08937FA4 + 4 * 4 + 2, 93);
        CHECK(game::decoration_colour(eboot.bytes, 948) == 0xFFD35D);
        fake_eboot other_icon = eboot;
        other_icon.u8(0x0899A238 + 948 * 0x18 + 5, 42);
        CHECK(throws([&] { (void) game::decoration_colour(other_icon.bytes, 948); }));
        for (const unsigned char colour : {9, 11}) {
            fake_eboot wrong = eboot;
            wrong.u8(0x0899A238 + 948 * 0x18 + 6, colour);
            CHECK(throws([&] { (void) game::decoration_colour(wrong.bytes, 948); }));
        }
    }

    void decoration_price_from_item_record() {
        fake_eboot eboot;
        eboot.u16(0x0899A238 + 969 * 0x18 + 0x0C, 750);
        CHECK(game::decoration_price(eboot.bytes, 969) == 750);
        // the smithy charges at least 1, so a price of 0 is kept
        eboot.u16(0x0899A238 + 969 * 0x18 + 0x0C, 0);
        CHECK(game::decoration_price(eboot.bytes, 969) == 0);
        eboot.u16(0x0899A238 + 969 * 0x18 + 0x0E, 0x0099);
        CHECK(throws([&] { (void) game::decoration_price(eboot.bytes, 969); }));
    }

    void item_look_reads_icon_and_colour() {
        fake_eboot eboot;
        eboot.u8(0x0899A238 + 5 * 0x18 + 5, 7);
        eboot.u8(0x0899A238 + 5 * 0x18 + 6, 2);
        eboot.u8(0x08937FA4 + 2 * 4, 0x73);
        eboot.u8(0x08937FA4 + 2 * 4 + 1, 0xCB);
        eboot.u8(0x08937FA4 + 2 * 4 + 2, 0x8D);
        const game::item_look look = game::item_look_of(eboot.bytes, 5);
        CHECK(look.icon == 7);
        CHECK(look.colour == 0x73CB8D);
        eboot.u8(0x0899A238 + 5 * 0x18 + 6, 11);
        CHECK(throws([&] { (void) game::item_look_of(eboot.bytes, 5); }));
    }

    void item_icons_cut_from_sprites() {
        fake_eboot eboot;
        eboot.u16(0x08938014 + 2 * 3, 0x150);
        eboot.u16(0x08938014 + 0x70 + 2 * 3, 0x151);
        eboot.u16(0x08938014 + 2 * 7, 0x152);
        eboot.u16(0x08938014 + 0x70 + 2 * 7, 0x153);
        eboot.sprite(0x150, 24, 0, 24, 0x8000);
        eboot.sprite(0x151, 0, 24, 16, 0x8001);
        eboot.sprite(0x152, 0, 0, 24, 0x8001);
        eboot.sprite(0x153, 40, 24, 16, 0x8000);
        const std::vector<game::icon> icons = game::read_item_icons(eboot.bytes, marked_sheet(), {3, 7});
        CHECK(icons.size() == 4);
        const auto pixel = [&](const std::string& name, const int size) {
            const auto found = std::ranges::find_if(icons, [&](const game::icon& icon) { return icon.name == name && icon.size == size; });
            CHECK(found != icons.end() && found->image.width == size && found->image.height == size);
            return found == icons.end() ? std::string() : found->image.pixels.substr(0, 4);
        };
        CHECK((pixel("item_3", 24) == std::string{24, 0, 0, static_cast<char>(255)}));
        CHECK((pixel("item_3", 16) == std::string{0, 24, 1, static_cast<char>(255)}));
        CHECK((pixel("item_7", 24) == std::string{0, 0, 1, static_cast<char>(255)}));
        CHECK((pixel("item_7", 16) == std::string{40, 24, 0, static_cast<char>(255)}));
    }

    // the tables of the weapon properties at the addresses of the game; a record stands at 0
    constexpr std::uint32_t WEAPON_BASE = 0x08801A4C;
    constexpr std::uint32_t WEAPON_PAIRS = WEAPON_BASE + 0x175208;

    void put(fake_eboot& eboot, const std::uint32_t offset, const int value) {
        eboot.u8(WEAPON_BASE + offset, static_cast<unsigned char>(value));
    }

    void put_pair(fake_eboot& eboot, const std::uint32_t row, const std::array<std::uint16_t, 5>& values) {
        for (std::uint32_t at = 0; at < 5; at++) {
            eboot.u16(WEAPON_PAIRS + 10 * row + 2 * at, values.at(at));
        }
    }

    game::weapon weapon_of_class(const int weapon_class, const int index = 1) {
        return {.ranged = weapon_class == 1 || weapon_class == 5 || weapon_class == 10, .index = index, .name = "Made up", .rarity = 1, .price = 1, .attack = 100, .slots = 0,
                .weapon_class = weapon_class};
    }

    // whether it throws with this one byte of a good record changed
    template <typename Read>
    bool refuses(const fake_eboot& good, const std::uint32_t offset, const int value, const Read& read) {
        fake_eboot broken = good;
        put(broken, offset, value);
        return throws([&] { (void) read(broken.bytes); });
    }

    void attack_factor_has_to_be_a_factor() {
        fake_eboot eboot;
        eboot.u16(WEAPON_BASE + 0x1366B8 + 4 * 7, 480);
        CHECK(game::read_attack_factor(eboot.bytes, 7) == 480);
        CHECK(throws([&] { (void) game::read_attack_factor(eboot.bytes, 6); }));
        eboot.u16(WEAPON_BASE + 0x1366B8 + 4 * 6, 1001);
        CHECK(throws([&] { (void) game::read_attack_factor(eboot.bytes, 6); }));
        eboot.u16(WEAPON_BASE + 0x1366B8 + 4 * 6 + 2, 0xFFFF);
        CHECK(throws([&] { (void) game::read_attack_factor(eboot.bytes, 6); }));
    }

    void two_attributes_stop_at_the_end_mark() {
        fake_eboot eboot;
        put_pair(eboot, 0, {5, 0x10, 18, 0x2, 12});
        put_pair(eboot, 1, {0xFFFF, 0, 0, 0, 0});
        const game::two_attributes pairs = game::read_two_attributes(eboot.bytes);
        CHECK(pairs.size() == 1 && pairs.at(5).size() == 2);
        CHECK(pairs.at(5).at(0).kind == game::attribute_kind::fire && pairs.at(5).at(0).value == 18);
        CHECK(pairs.at(5).at(1).kind == game::attribute_kind::poison && pairs.at(5).at(1).value == 12);
        const auto read = [](const std::string& bytes) { return game::read_two_attributes(bytes); };
        CHECK(refuses(eboot, 0x175208 + 2, 0x3, read)); // two kinds in one
        CHECK(refuses(eboot, 0x175208 + 8, 0, read)); // no value
        for (std::uint32_t row = 1; row < 100; row++) {
            put_pair(eboot, row, {static_cast<std::uint16_t>(5 + row), 0x10, 18, 0x2, 12});
        }
        CHECK(throws([&] { (void) game::read_two_attributes(eboot.bytes); }));
        // the weapon has to be there and has to be a pair of dual blades
        CHECK(!throws([&] { game::check_two_attributes(pairs, {weapon_of_class(6, 5)}); }));
        CHECK(throws([&] { game::check_two_attributes(pairs, {weapon_of_class(6, 4)}); }));
        CHECK(throws([&] { game::check_two_attributes(pairs, {weapon_of_class(7, 5)}); }));
        CHECK(throws([&] { game::check_two_attributes(pairs, {weapon_of_class(10, 5)}); }));
    }

    void blade_properties_reject_what_the_game_lacks() {
        fake_eboot eboot;
        // class 7 points at a row of seven bounds, here at 0x100
        eboot.u16(WEAPON_BASE + 0x174CEC + 4 * 7, static_cast<std::uint16_t>((WEAPON_BASE + 0x100) & 0xFFFF));
        eboot.u16(WEAPON_BASE + 0x174CEC + 4 * 7 + 2, static_cast<std::uint16_t>((WEAPON_BASE + 0x100) >> 16));
        for (int colour = 0; colour < 7; colour++) {
            put(eboot, 0x100 + 14 + 2 * colour, 10 * (colour + 1));
        }
        for (const auto& [offset, value] : std::vector<std::pair<int, int>>{{8, 1}, {9, 6}, {12, 8}, {13, 0xF6}, {14, 4}, {15, 54}, {16, 3}, {17, 20}}) {
            put(eboot, offset, value);
        }
        const auto read = [](const std::string& bytes) {
            game::weapon weapon = weapon_of_class(7);
            game::read_blade_properties(bytes, 0, {}, weapon);
            return weapon;
        };
        const game::weapon good = read(eboot.bytes);
        CHECK(good.defence == 8 && good.affinity == -10 && good.attributes.size() == 2);
        CHECK(good.attributes.at(0).kind == game::attribute_kind::dragon && good.attributes.at(0).value == 54);
        CHECK(good.attributes.at(1).kind == game::attribute_kind::sleep && good.attributes.at(1).value == 20);
        CHECK(good.sharpness->level == 6 && (good.sharpness->bounds == std::array<int, 7>{10, 20, 30, 40, 50, 60, 70}));
        CHECK(refuses(eboot, 14, 6, read)); // no sixth element
        CHECK(refuses(eboot, 14, 0, read)); // a value without an element
        CHECK(refuses(eboot, 15, 0, read)); // an element without a value
        CHECK(refuses(eboot, 16, 4, read)); // no fourth status
        CHECK(refuses(eboot, 9, 7, read)); // no such level
        CHECK(refuses(eboot, 0x100 + 14 + 2 * 3, 1, read)); // a colour ends before the one below it
        CHECK(refuses(eboot, 0x100 + 14 + 1, 0xFF, read)); // below 0
        CHECK(refuses(eboot, 0x174CEC + 4 * 7 + 3, 0, read)); // the pointer lies before the program
        CHECK(throws([&] {
            game::weapon weapon = weapon_of_class(7, 5);
            game::read_blade_properties(eboot.bytes, 0, {{5, good.attributes}}, weapon);
        }));
    }

    void ranged_properties_reject_what_the_game_lacks() {
        fake_eboot eboot;
        for (const auto& [offset, value] : std::vector<std::pair<int, int>>{{26, 5}, {27, 3}, {29, 20}, {32, 2}, {33, 5}, {34, 12}}) {
            put(eboot, offset, value);
        }
        for (int level = 0; level < 4; level++) {
            put(eboot, 0x1748E8 + 8 + level, 11 + level);
        }
        const auto bow = [](const std::string& bytes) {
            game::weapon weapon = weapon_of_class(10);
            game::read_ranged_properties(bytes, 0, weapon);
            return weapon;
        };
        const game::weapon good = bow(eboot.bytes);
        CHECK(good.defence == 5 && good.affinity == 20 && good.charge_levels == 3 && (good.shots == std::vector<int>{11, 12, 13, 14}));
        CHECK(good.attributes.size() == 1 && good.attributes.front().kind == game::attribute_kind::ice);
        CHECK(refuses(eboot, 27, 1, bow));
        CHECK(refuses(eboot, 27, 5, bow));
        CHECK(refuses(eboot, 0x1748E8 + 8 + 3, 15, bow)); // also the shot Capacity Up adds
        CHECK(refuses(eboot, 33, 6, bow));

        fake_eboot gun;
        for (const auto& [offset, value] : std::vector<std::pair<int, int>>{{19, 3}, {27, 6}, {35, 6}}) {
            put(gun, offset, value);
        }
        gun.u16(WEAPON_BASE + 0x174EF8 + 4 * 3, static_cast<std::uint16_t>((WEAPON_BASE + 0x100) & 0xFFFF));
        gun.u16(WEAPON_BASE + 0x174EF8 + 4 * 3 + 2, static_cast<std::uint16_t>((WEAPON_BASE + 0x100) >> 16));
        // a pointer behind the last table too, only the number of the table is wrong
        gun.u16(WEAPON_BASE + 0x174EF8 + 4 * 4, static_cast<std::uint16_t>((WEAPON_BASE + 0x100) & 0xFFFF));
        gun.u16(WEAPON_BASE + 0x174EF8 + 4 * 4 + 2, static_cast<std::uint16_t>((WEAPON_BASE + 0x100) >> 16));
        for (int stage = 0; stage < 5; stage++) {
            put(gun, 0x100 + 0x18 * stage, 10 * stage);
        }
        // how fast and how far it shoots with the last one, 0.8 and 1.25
        gun.u16(WEAPON_BASE + 0x100 + 0x18 * 4 + 4, 0xCCCD);
        gun.u16(WEAPON_BASE + 0x100 + 0x18 * 4 + 6, 0x3F4C);
        gun.u16(WEAPON_BASE + 0x100 + 0x18 * 4 + 0x16, 0x3FA0);
        gun.u16(WEAPON_BASE + 0x100 + 0x18 * 4 + 10, 0x3FC0); // 1.5 of the spread
        gun.u16(WEAPON_BASE + 0x100 + 0x18 * 4 + 0xE, 0x3FE0); // 1.75 of the fall
        gun.u16(WEAPON_BASE + 0x100 + 0x18 * 4 + 0x12, 0x4030); // 2.75 of the sway
        const auto bowgun = [](const std::string& bytes) {
            game::weapon weapon = weapon_of_class(1);
            game::read_ranged_properties(bytes, 0, weapon);
            return weapon;
        };
        const game::weapon made = bowgun(gun.bytes);
        CHECK(made.bowgun->reload == 9 && made.bowgun->recoil == 6 && (made.bowgun->stage_attack == std::array<int, 5>{0, 10, 20, 30, 40}));
        CHECK(std::abs(made.bowgun->shot_speed - 0.8) < 1e-6 && made.bowgun->shot_reach == 1.25 && made.bowgun->shot_spread == 1.5);
        CHECK(made.bowgun->shot_fall == 1.75 && made.bowgun->shot_sway == 2.75);
        CHECK(refuses(gun, 0x100 + 0x18 * 4 + 7, 0, bowgun));
        CHECK(refuses(gun, 35, 7, bowgun));
        CHECK(refuses(gun, 35, 0xFC, bowgun)); // -4
        CHECK(refuses(gun, 27, 7, bowgun));
        CHECK(refuses(gun, 19, 4, bowgun));
    }

    // the game names the sprites of its status marks in the order poison, sleep, paralysis; they lie in the second image of page 0
    void status_icons_cut_from_sprites() {
        fake_eboot eboot;
        const std::array<std::uint16_t, 3> sprites = {0x17, 0x14, 0x15};
        const std::array<int, 3> lefts = {24, 0, 12};
        for (std::size_t bit = 0; bit < 3; bit++) {
            eboot.u16(0x08938134 + 2 * static_cast<std::uint32_t>(bit), sprites.at(bit));
            eboot.sprite(sprites.at(bit), lefts.at(bit), 20, 12, 0x8001, 0);
            eboot.u16(0x089366F0 + 12 * static_cast<std::uint32_t>(sprites.at(bit)) + 6, 16);
        }
        const std::vector<game::icon> icons = game::read_status_icons(eboot.bytes, marked_sheet());
        CHECK(icons.size() == 3);
        const auto corner = [&](const std::string& name) {
            const auto found = std::ranges::find(icons, name, &game::icon::name);
            CHECK(found != icons.end() && found->size == 16 && found->image.width == 12 && found->image.height == 16);
            return found == icons.end() ? std::array<unsigned char, 4>{} : pixel_at(found->image, 0, 0);
        };
        CHECK((corner("poison") == std::array<unsigned char, 4>{24, 20, 1, 255}));
        CHECK((corner("sleep") == std::array<unsigned char, 4>{0, 20, 1, 255}));
        CHECK((corner("paralysis") == std::array<unsigned char, 4>{12, 20, 1, 255}));
        fake_eboot other_page = eboot;
        other_page.u16(0x089366F0 + 12 * 0x14 + 10, 11);
        CHECK(throws([&] { (void) game::read_status_icons(other_page.bytes, marked_sheet()); }));
        fake_eboot other_size = eboot;
        other_size.u16(0x089366F0 + 12 * 0x14 + 6, 12);
        CHECK(throws([&] { (void) game::read_status_icons(other_size.bytes, marked_sheet()); }));
    }

    // the note the details screen draws beside a hunting horn, on the sheet of the status marks
    void note_icon_cut_from_its_sprite() {
        fake_eboot eboot;
        eboot.sprite(0x177, 12, 20, 12, 0x8001, 0);
        eboot.u16(0x089366F0 + 12 * 0x177 + 6, 16);
        const game::icon note = game::read_note_icon(eboot.bytes, marked_sheet());
        CHECK(note.name == "note" && note.size == 16 && note.image.width == 12 && note.image.height == 16);
        CHECK((pixel_at(note.image, 0, 0) == std::array<unsigned char, 4>{12, 20, 1, 255}));
        eboot.u16(0x089366F0 + 12 * 0x177 + 6, 12);
        CHECK(throws([&] { (void) game::read_note_icon(eboot.bytes, marked_sheet()); }));
    }

    // an EBOOT of zeros and a PRELOAD.BIN of zeros with the code and data read_save_cipher reads, at the game's addresses
    class fake_save_code {
    private:
        static constexpr std::uint32_t EBOOT_BASE = 0x08801A4C;
        static constexpr std::uint32_t PRELOAD_BASE = 0x089C752C;

        static void put(std::string& bytes, const std::size_t at, const std::uint32_t word) {
            for (std::size_t i = 0; i < 4; i++) {
                bytes.at(at + i) = static_cast<char>((word >> (8 * i)) & 0xFF);
            }
        }

    public:
        static constexpr std::array<std::uint32_t, 16> KEY_OFFSETS = {0, 0x20, 0x2C, 0x34, 0x3C, 0x44, 0x4C, 0x54, 0x5C, 0x64, 0x6C, 0x74, 0x7C, 0x84, 0x8C, 0x94};
        std::string eboot = std::string(0x089B0000 - EBOOT_BASE, '\0');
        std::string preload = std::string(3064, '\0');
        std::string japan_key;
        std::string western_key;

        void code(const std::uint32_t address, const std::uint32_t word) {
            put(eboot, address - EBOOT_BASE, word);
        }

        void data(const std::uint32_t address, const std::string& bytes) {
            eboot.replace(address - EBOOT_BASE, bytes.size(), bytes);
        }

        // lui a0 and addiu a0 to target, then lui a1 and addiu a1 to source, at the preload address
        void pair(const std::uint32_t at, const std::uint32_t target, const std::uint32_t source) {
            const auto high = [](const std::uint32_t address) { return ((address >> 16) + ((address & 0x8000) != 0 ? 1 : 0)) & 0xFFFF; };
            put(preload, at - PRELOAD_BASE, 0x3C040000 | high(target));
            put(preload, at - PRELOAD_BASE + 4, 0x24840000 | (target & 0xFFFF));
            put(preload, at - PRELOAD_BASE + 8, 0x3C050000 | high(source));
            put(preload, at - PRELOAD_BASE + 12, 0x24A50000 | (source & 0xFFFF));
        }

        fake_save_code() {
            for (std::size_t i = 0; i < 16; i++) {
                japan_key += static_cast<char>(0xA0 + i);
                western_key += static_cast<char>(0x40 + i);
                // addiu v1 or v0 from zero, the odd ones with a negative immediate whose low byte is the key byte
                const std::uint32_t word = (i % 2 == 0 ? 0x24030000 : 0x2402FF00) | (0xA0 + static_cast<std::uint32_t>(i));
                code(0x088C2384 + KEY_OFFSETS.at(i), word);
                code(0x088C40A4 + KEY_OFFSETS.at(i), word);
            }
            data(0x089AFF98, "JAPANSALT-0123456789");
            std::string table;
            for (int i = 0; i < 256; i++) {
                table += static_cast<char>((i * 7 + 3) & 0xFF);
            }
            data(0x089AFD58, table);
            code(0x088C58AC, 0x24031234);
            code(0x088C58C0, 0x34035678);
            code(0x088C58D4, 0x2402215F);
            code(0x088C58D8, 0x3405FF8F);
            code(0x088C58E8, 0x3403DFA3);
            code(0x088C58EC, 0x3402FFEF);
            pair(0x089C77B8, 0x489AFF98, 0x089C8020);
            pair(0x089C77E4, 0x488C2384, 0x089C8038);
            preload.replace(0x089C8020 - PRELOAD_BASE, 20, "WESTERNSALT-abcdefgh");
            preload.replace(0x089C8038 - PRELOAD_BASE, 16, western_key);
        }
    };

    void save_cipher_from_code() {
        const fake_save_code code;
        const game::save_cipher cipher = game::read_save_cipher(code.eboot, code.preload);
        CHECK(cipher.japan.psp_key == code.japan_key);
        CHECK(cipher.japan.salt == "JAPANSALT-0123456789");
        CHECK(cipher.western.psp_key == code.western_key);
        CHECK(cipher.western.salt == "WESTERNSALT-abcdefgh");
        CHECK(cipher.decode_table.size() == 256);
        CHECK(static_cast<unsigned char>(cipher.decode_table.at(0)) == 3 && static_cast<unsigned char>(cipher.decode_table.at(255)) == ((255 * 7 + 3) & 0xFF));
        CHECK(cipher.seed_default_low == 0x1234);
        CHECK(cipher.seed_default_high == 0x5678);
        CHECK(cipher.multiplier_low == 0x215F);
        CHECK(cipher.modulus_low == 0xFF8F);
        CHECK(cipher.multiplier_high == 0xDFA3);
        CHECK(cipher.modulus_high == 0xFFEF);
    }

    void save_cipher_rejects_odd_code() {
        const auto refused = [](const fake_save_code& code) {
            try {
                (void) game::read_save_cipher(code.eboot, code.preload);
            }
            catch (const std::runtime_error&) {
                return true;
            }
            return false;
        };
        fake_save_code ori_key;
        ori_key.code(0x088C2384 + 0x20, 0x340200A1);
        CHECK(refused(ori_key));
        fake_save_code other_copy;
        other_copy.code(0x088C40A4 + 0x2C, 0x24020011);
        CHECK(refused(other_copy));
        fake_save_code repeated;
        repeated.data(0x089AFD58 + 5, std::string(1, repeated.eboot.at(0x089AFD58 + 6 - 0x08801A4C)));
        CHECK(refused(repeated));
        fake_save_code constant_from_register;
        constant_from_register.code(0x088C58D8, 0x3485FF8F);
        CHECK(refused(constant_from_register));
        // the steps of the key divide by the modulus
        fake_save_code zero_modulus;
        zero_modulus.code(0x088C58D8, 0x24050000);
        CHECK(refused(zero_modulus));
        fake_save_code no_salt_pair;
        no_salt_pair.preload.replace(0x089C77B8 - 0x089C752C, 16, std::string(16, '\0'));
        CHECK(refused(no_salt_pair));
        fake_save_code two_key_pairs;
        two_key_pairs.pair(0x089C7600, 0x488C2384, 0x089C8038);
        CHECK(refused(two_key_pairs));
        fake_save_code no_source;
        no_source.preload.replace(0x089C77E4 - 0x089C752C + 8, 8, std::string(8, '\0'));
        CHECK(refused(no_source));
        fake_save_code source_outside;
        source_outside.pair(0x089C77E4, 0x488C2384, 0x089C8120 - 8);
        CHECK(refused(source_outside));
    }

    // a quest subfile as the game lays it out: a table of offsets ending in 0, then one record per quest
    std::string quest_subfile(const std::vector<std::pair<int, std::string>>& quests) {
        constexpr std::size_t id_at = 0x18;
        constexpr std::size_t name_at = 0x34;
        std::vector<std::string> records;
        for (const auto& [id, name] : quests) {
            std::string record(name_at, '\0');
            record.at(id_at) = static_cast<char>(id & 0xFF);
            record.at(id_at + 1) = static_cast<char>(id >> 8);
            record += name + std::string(1, '\0') + "Hunt something" + std::string(4, '\0');
            records.push_back(record);
        }
        std::string table;
        std::size_t offset = 4 * quests.size() + 4;
        const auto put = [&](const std::size_t value) {
            for (int shift = 0; shift < 32; shift += 8) {
                table.push_back(static_cast<char>((value >> shift) & 0xFF));
            }
        };
        for (const std::string& record : records) {
            put(offset);
            offset += record.size();
        }
        put(0);
        for (const std::string& record : records) {
            table += record;
        }
        return table;
    }

    void test_quests_in_reads_records() {
        const std::vector<game::quest> quests = game::quests_in(quest_subfile({{10104, "First Quest"}, {10302, "Second Quest"}}));
        CHECK(quests.size() == 2);
        CHECK(quests.at(0).id == 10104 && quests.at(0).name == "First Quest");
        CHECK(quests.at(1).id == 10302 && quests.at(1).name == "Second Quest");
    }

    void test_quests_in_rejects_broken_record() {
        const std::string good = quest_subfile({{10104, "First Quest"}, {10302, "Second Quest"}});
        // the last name runs into the end of the subfile without its zero
        const std::string cut = good.substr(0, good.find("Second Quest") + 6);
        CHECK(throws([&] { (void) game::quests_in(cut); }));
        // the first offset has to sit right after the zero that ends the table
        std::string shifted = good;
        shifted.at(0) = static_cast<char>(shifted.at(0) + 4);
        CHECK(throws([&] { (void) game::quests_in(shifted); }));
        // the offsets of the table have to rise
        std::string repeated = good;
        repeated.replace(4, 4, good.substr(0, 4));
        std::string message;
        try {
            (void) game::quests_in(repeated);
        }
        catch (const std::runtime_error& error) {
            message = error.what();
        }
        CHECK(message.find("out of order") != std::string::npos);
        // a record too short to reach its name
        CHECK(throws([] { (void) game::quests_in(std::string("\x08\0\0\0\0\0\0\0\0\0\0\0", 12)); }));
        CHECK(throws([] { (void) game::quests_in(""); }));
    }

    void test_model_writes_quests() {
        game::data game = small_game();
        game.quests.push_back({10104, "First Quest"});
        game.quests.push_back({10204, " Padded Quest "});
        const model::database database = model::build(game);
        CHECK(column_of(database, "QUESTS", "ID") == (std::vector<std::string>{"10104", "10204", "10302", "10501"}));
        CHECK(column_of(database, "QUESTS", "NAME") == (std::vector<std::string>{"'First Quest'", "'Padded Quest'", "'Second Quest'", "'Third Quest'"}));
    }

    // two quests with the same chances share one list
    void test_model_writes_what_quests_give() {
        game::data game = small_game();
        const game::chance_list ores = {{1, 2, 70}, {2, 1, 30}};
        game.quests.at(0).rewards = {{game::reward_kind::main, 0, ores}, {game::reward_kind::hunted, 4, {{3, 1, 100}}}};
        game.quests.at(0).supplies = {{3, 5}, {1, 1}};
        game.quests.at(0).requirement = "HR 2 Or Above Only";
        game.event_quests = {{.id = 60001, .name = "Event Quest", .rank = game::guide_rank::g, .giver = game::quest_giver::event, .type = game::quest_type::epic, .stars = 10, .map = 4, .goal = "Hunt", .rewards = {{game::reward_kind::main, 0, ores}}}};
        const model::database database = model::build(game);
        CHECK(column_of(database, "QUESTS", "ID") == (std::vector<std::string>{"10104", "10302", "10501", "60001"}));
        CHECK(column_of(database, "QUESTS", "GIVER") == (std::vector<std::string>{"'village'", "'village'", "'village'", "'event'"}));
        CHECK(column_of(database, "QUESTS", "TYPE") == (std::vector<std::string>{"'slaying'", "'slaying'", "'slaying'", "'epic'"}));
        CHECK(column_of(database, "QUESTS", "RANK") == (std::vector<std::string>{"'low'", "'low'", "'low'", "'g'"}));
        CHECK(column_of(database, "QUESTS", "STARS").back() == "10" && column_of(database, "QUESTS", "MAP_ID").back() == "4" && column_of(database, "QUESTS", "GOAL").back() == "'Hunt'");
        CHECK(column_of(database, "QUESTS", "REQUIREMENT") == (std::vector<std::string>{"'HR 2 Or Above Only'", "NULL", "NULL", "NULL"}));
        CHECK(column_of(database, "QUEST_REWARD", "QUEST_ID") == (std::vector<std::string>{"10104", "10104", "60001"}));
        CHECK(column_of(database, "QUEST_REWARD", "KIND") == (std::vector<std::string>{"'main'", "'hunted'", "'main'"}));
        CHECK(column_of(database, "QUEST_REWARD", "CONDITION") == (std::vector<std::string>{"NULL", "4", "NULL"}));
        CHECK(column_of(database, "QUEST_REWARD", "LIST_ID") == (std::vector<std::string>{"1", "2", "1"}));
        CHECK(column_of(database, "CHANCE_LIST", "ID") == (std::vector<std::string>{"1", "2"}));
        CHECK(column_of(database, "CHANCE_LIST_ITEM", "LIST_ID") == (std::vector<std::string>{"1", "1", "2"}));
        CHECK(column_of(database, "CHANCE_LIST_ITEM", "ITEM_ID") == (std::vector<std::string>{"1", "2", "3"}));
        CHECK(column_of(database, "CHANCE_LIST_ITEM", "AMOUNT") == (std::vector<std::string>{"2", "1", "1"}));
        CHECK(column_of(database, "CHANCE_LIST_ITEM", "CHANCE") == (std::vector<std::string>{"70", "30", "100"}));
        CHECK(column_of(database, "QUEST_SUPPLY", "ITEM_ID") == (std::vector<std::string>{"3", "1"}));
        CHECK(column_of(database, "QUEST_SUPPLY", "AMOUNT") == (std::vector<std::string>{"5", "1"}));
    }

    void test_model_writes_the_ways_of_monsters() {
        game::data game = small_game();
        game.creatures = {{.kind = 11, .name = "Test Wyvern", .large = true, .icon = 3, .type = "Flying Wyvern", .parts = {}, .poison = {}, .statuses = {}}, {.kind = 16, .name = "Test Raptor", .large = false, .icon = 0, .type = "Bird Wyvern", .parts = {}, .poison = {}, .statuses = {}}};
        game.quests.at(0).creatures = {{.kind = 11, .x = 5, .area = 3, .health = 1920, .route = 1}, {.kind = 16, .x = 1, .area = 2, .health = 42}};
        // nobody has followed the last one
        game.routes = {{.kind = 11, .map = 4, .round = {8}, .areas = {{.area = 8, .share = 1}}}, {.kind = 11, .map = 4, .round = {3, 1, 2}, .returns = true, .areas = {{.area = 3, .share = 0.5, .spot = {20, 30}}, {.area = 1, .share = 0.25}, {.area = 2, .share = 0.25}}, .ways = {{3, 1, 0.75}, {1, 2, 0.25}}, .chain = {{3, {{1, 0.75}, {2, 0.25}}}, {1}, {2, {{0, 1}}}}}, {.kind = 11, .map = 5}};
        game.routes.at(1).sleeps = true;
        game.routes.at(1).nest = game::route_nest{.area = 2, .x = 0, .z = 0, .spot = {60, 70}};
        game.routes.at(2).sleeps = true;
        const model::database database = model::build(game);
        CHECK(column_of(database, "QUEST_MONSTER", "ROUTE_ID") == (std::vector<std::string>{"2", "NULL"}));
        CHECK(column_of(database, "ROUTE", "ID") == (std::vector<std::string>{"1", "2", "3"}) && column_of(database, "ROUTE", "CREATURE_ID") == (std::vector<std::string>{"11", "11", "11"}));
        CHECK(column_of(database, "ROUTE", "MAP_ID") == (std::vector<std::string>{"4", "4", "5"}));
        CHECK(column_of(database, "ROUTE_WALK", "ROUTE_ID") == (std::vector<std::string>{"1", "2"}) && column_of(database, "ROUTE_WALK", "RETURNS") == (std::vector<std::string>{"false", "true"}));
        CHECK(column_of(database, "ROUTE", "SLEEPS") == (std::vector<std::string>{"false", "true", "true"}) && column_of(database, "ROUTE", "NEST_AREA") == (std::vector<std::string>{"NULL", "2", "NULL"}));
        CHECK(column_of(database, "ROUTE", "NEST_X") == (std::vector<std::string>{"NULL", "60", "NULL"}) && column_of(database, "ROUTE", "NEST_Y") == (std::vector<std::string>{"NULL", "70", "NULL"}));
        CHECK(column_of(database, "ROUTE_AREA", "PICTURE_X").at(1) == "20" && column_of(database, "ROUTE_AREA", "PICTURE_Y").at(1) == "30");
        CHECK(column_of(database, "ROUTE_STEP", "ROUTE_ID") == (std::vector<std::string>{"1", "2", "2", "2"}) && column_of(database, "ROUTE_STEP", "AREA") == (std::vector<std::string>{"8", "3", "1", "2"}));
        CHECK(column_of(database, "ROUTE_STEP", "POSITION") == (std::vector<std::string>{"0", "0", "1", "2"}));
        CHECK(column_of(database, "ROUTE_AREA", "AREA") == (std::vector<std::string>{"8", "3", "1", "2"}) && column_of(database, "ROUTE_AREA", "SHARE").at(1) == "0.5");
        CHECK(column_of(database, "ROUTE_WAY", "FROM_AREA") == (std::vector<std::string>{"3", "1"}) && column_of(database, "ROUTE_WAY", "TO_AREA") == (std::vector<std::string>{"1", "2"}) && column_of(database, "ROUTE_WAY", "CHANCE") == (std::vector<std::string>{"0.75", "0.25"}));
        CHECK(column_of(database, "ROUTE_STOP", "ROUTE_ID") == (std::vector<std::string>{"2", "2", "2"}) && column_of(database, "ROUTE_STOP", "STOP") == (std::vector<std::string>{"0", "1", "2"}) && column_of(database, "ROUTE_STOP", "AREA") == (std::vector<std::string>{"3", "1", "2"}));
        CHECK(column_of(database, "ROUTE_TURN", "FROM_STOP") == (std::vector<std::string>{"0", "0", "2"}) && column_of(database, "ROUTE_TURN", "TO_STOP") == (std::vector<std::string>{"1", "2", "0"}) && column_of(database, "ROUTE_TURN", "CHANCE") == (std::vector<std::string>{"0.75", "0.25", "1"}));
    }

    void test_model_writes_what_creatures_give() {
        game::data game = small_game();
        const game::monster_part hide{.cut = 50, .impact = 40, .shot = 30, .fire = 5, .water = 6, .ice = 7, .thunder = 8, .dragon = 9, .stun = 10};
        game.creatures = {{.kind = 11, .name = "Test Wyvern ", .large = true, .icon = 3, .type = "Flying Wyvern", .parts = {{0, hide}, {2, hide}}, .poison = {110, 150, 10, 0, 0, 0, 75},
                           .statuses = {{.kind = game::status::sleep, .threshold = 150, .drain_frames = 300, .drain = 5, .growth = 50}},
                           .breaks = {{.number = 0, .part = 2, .times = 2, .needs = {game::attack_kind::cut, game::attack_kind::ice}, .below = 60, .all_of_them = true}, {.number = std::nullopt, .part = 0, .times = 1, .falls_off = true}}},
                          {.kind = 16, .name = "Test Raptor", .large = false, .icon = 0, .type = "Bird Wyvern", .parts = {{0, hide}}, .poison = {-1, 0, 0, 0, 0, 0, 0}, .statuses = {}}};
        const game::chance_list ores = {{1, 1, 100}};
        const game::chance_list scales = {{2, 1, 60}, {3, 2, 40}};
        // the raptor of the second wave stands where the first one did
        game.quests.at(0).creatures = {{.kind = 11, .x = 5, .area = 3, .health = 1920}, {.kind = 16, .x = 1, .area = 2, .health = 42}, {.kind = 16, .x = 1, .area = 2, .health = 42}, {.kind = 16, .x = 2, .area = 2, .health = 42}};
        game.quests.at(0).targets = {{11, 1}, {16, 8}};
        game.carves = {{11, game::guide_rank::high, game::carve_place::tail, 1, scales}, {16, game::guide_rank::first, game::carve_place::body, 2, ores}};
        game.creature_rewards = {{11, game::guide_rank::high, std::nullopt, std::nullopt, ores}, {11, game::guide_rank::high, 1, 2, scales}, {11, game::guide_rank::g, 1, 2, scales}};
        const model::database database = model::build(game);
        CHECK(column_of(database, "CREATURE", "NAME") == (std::vector<std::string>{"'Test Wyvern'", "'Test Raptor'"}));
        CHECK(column_of(database, "CREATURE", "LARGE") == (std::vector<std::string>{"true", "false"}) && column_of(database, "CREATURE", "ICON") == (std::vector<std::string>{"3", "0"}));
        CHECK(column_of(database, "CREATURE", "TYPE") == (std::vector<std::string>{"'Flying Wyvern'", "'Bird Wyvern'"}));
        CHECK(column_of(database, "CREATURE_PART", "POSITION") == (std::vector<std::string>{"0", "2", "0"}));
        CHECK(column_of(database, "CREATURE_PART", "CUT").front() == "50" && column_of(database, "CREATURE_PART", "ICE").front() == "7" && column_of(database, "CREATURE_PART", "STUN").front() == "10");
        CHECK(column_of(database, "CREATURE_BREAK", "CREATURE_ID") == (std::vector<std::string>{"11", "11"}) && column_of(database, "CREATURE_BREAK", "NUMBER") == (std::vector<std::string>{"0", "NULL"}));
        CHECK(column_of(database, "CREATURE_BREAK", "PART") == (std::vector<std::string>{"2", "0"}) && column_of(database, "CREATURE_BREAK", "TIMES") == (std::vector<std::string>{"2", "1"}));
        CHECK(column_of(database, "CREATURE_BREAK", "BELOW") == (std::vector<std::string>{"60", "NULL"}) && column_of(database, "CREATURE_BREAK", "ALL_OF_THEM") == (std::vector<std::string>{"true", "false"}));
        CHECK(column_of(database, "CREATURE_BREAK", "FALLS_OFF") == (std::vector<std::string>{"false", "true"}) && column_of(database, "CREATURE_BREAK_NEED", "KIND") == (std::vector<std::string>{"'cut'", "'ice'"}));
        CHECK(column_of(database, "CREATURE_STATUS", "STATUS") == (std::vector<std::string>{"'poison'", "'sleep'"}));
        CHECK(column_of(database, "CREATURE_STATUS", "THRESHOLD") == (std::vector<std::string>{"110", "150"}) && column_of(database, "CREATURE_STATUS", "DRAIN_FRAMES") == (std::vector<std::string>{"150", "300"}));
        CHECK(column_of(database, "QUEST_MONSTER", "CREATURE_ID") == (std::vector<std::string>{"11", "16", "16"}));
        CHECK(column_of(database, "QUEST_MONSTER", "POSITION") == (std::vector<std::string>{"0", "1", "2"}));
        CHECK(column_of(database, "QUEST_MONSTER", "AREA") == (std::vector<std::string>{"3", "2", "2"}) && column_of(database, "QUEST_MONSTER", "HEALTH") == (std::vector<std::string>{"1920", "42", "42"}));
        CHECK(column_of(database, "QUEST_TARGET", "CREATURE_ID") == (std::vector<std::string>{"11", "16"}) && column_of(database, "QUEST_TARGET", "COUNT") == (std::vector<std::string>{"1", "8"}));
        CHECK(column_of(database, "CARVE", "PLACE") == (std::vector<std::string>{"'tail'", "'body'"}) && column_of(database, "CARVE", "TIMES") == (std::vector<std::string>{"1", "2"}));
        CHECK(column_of(database, "CREATURE_REWARD", "RANK") == (std::vector<std::string>{"'high'", "'high'", "'g'"}));
        CHECK(column_of(database, "CREATURE_REWARD", "POSITION") == (std::vector<std::string>{"0", "1", "0"}));
        CHECK(column_of(database, "CREATURE_REWARD", "BREAK") == (std::vector<std::string>{"NULL", "1", "1"}) && column_of(database, "CREATURE_REWARD", "PART") == (std::vector<std::string>{"NULL", "2", "2"}));
        // the same list is there once
        const std::vector<std::string> carved = column_of(database, "CARVE", "LIST_ID");
        const std::vector<std::string> paid = column_of(database, "CREATURE_REWARD", "LIST_ID");
        CHECK(paid == (std::vector<std::string>{carved.at(1), carved.at(0), carved.at(0)}) && column_of(database, "CHANCE_LIST", "ID").size() == 2);
    }

    void test_model_writes_what_zones_give() {
        game::data game = small_game();
        game.maps = {{11, "Test Zone(Day)", 700, {{40, 0}, {41, 3}, {42, std::nullopt}}, false, 423}, {16, "Test Zone(Nght)", 700, {{40, 0}}, false, 423}, {14, "Test Tower", 701, {{50, 0}, {51, 1}}, true, 426}};
        game.card_pictures = {{"parchment", {1, 1, "ijkl"}}, {"zone_423", {1, 1, "mnop"}}};
        game.quests.at(0).monsters = "Test Wyvern,\nTest Raptor";
        game.map_pictures = {{700, {1, 1, "abcd"}}, {701, {1, 1, "efgh"}}};
        const game::chance_list ores = {{1, 1, 100}};
        const game::chance_list plants = {{2, 1, 60}, {3, 1, 30}};
        const auto point = [](const int area, const double x, const game::chance_list& list) {
            return game::quest_point{.area = area, .kind = game::gather_kind::mine, .x = x, .z = 5, .list = list, .spot = {x + 0.5, 7}};
        };
        for (game::quest& quest : game.quests) {
            quest.map = 11;
            quest.rank = game::guide_rank::low;
        }
        // the third quest has another list and is without the second point, the fourth is the only one of its rank
        game.quests.at(0).points = {point(1, 2, ores), point(2, 9, plants)};
        game.quests.at(1).points = {point(1, 2, ores), point(2, 9, plants)};
        game.quests.at(2).points = {point(1, 2, plants)};
        game.event_quests = {{.id = 60001, .name = "Event Quest", .rank = game::guide_rank::g, .giver = game::quest_giver::event, .map = 11, .points = {point(1, 2, plants), point(1, 3, ores)}}};
        const model::database database = model::build(game);
        CHECK(column_of(database, "MAP", "ID") == (std::vector<std::string>{"11", "16", "14"}) && column_of(database, "MAP", "PICTURE_ID") == (std::vector<std::string>{"1", "1", "2"}));
        CHECK(column_of(database, "MAP_PICTURE", "ID") == (std::vector<std::string>{"1", "2"}));
        CHECK(column_of(database, "MAP", "SIGN") == (std::vector<std::string>{"423", "423", "426"}) && column_of(database, "CARD_PICTURE", "NAME") == (std::vector<std::string>{"'parchment'", "'zone_423'"}));
        CHECK(column_of(database, "QUESTS", "MONSTERS").at(0) == "'Test Wyvern,\nTest Raptor'");
        CHECK(column_of(database, "MAP_AREA", "MAP_ID") == (std::vector<std::string>{"11", "11", "11", "16", "14", "14"}) && column_of(database, "MAP_AREA", "LABEL") == (std::vector<std::string>{"0", "3", "NULL", "0", "0", "1"}));
        CHECK(column_of(database, "GATHER_POINT", "AREA") == (std::vector<std::string>{"1", "1", "2"}) && column_of(database, "GATHER_POINT", "KIND") == (std::vector<std::string>{"'mine'", "'mine'", "'mine'"}));
        CHECK(column_of(database, "GATHER_POINT", "X").at(0) == "2.5" && column_of(database, "GATHER_POINT", "X").at(2) == "9.5");
        CHECK(column_of(database, "GATHER_LIST", "POINT_ID") == (std::vector<std::string>{"1", "1", "2", "3"}) && column_of(database, "GATHER_LIST", "RANK") == (std::vector<std::string>{"'low'", "'g'", "'g'", "'low'"}));
        const std::vector<std::string> lists = column_of(database, "GATHER_LIST", "LIST_ID");
        CHECK(lists.at(0) == lists.at(2) && lists.at(1) == lists.at(3) && lists.at(0) != lists.at(1));
        CHECK(column_of(database, "QUEST_GATHER", "QUEST_ID") == (std::vector<std::string>{"10501", "10501"}) && column_of(database, "QUEST_GATHER", "POINT_ID") == (std::vector<std::string>{"1", "3"}));
        CHECK(column_of(database, "QUEST_GATHER", "LIST_ID") == (std::vector<std::string>{lists.at(1), "NULL"}));
    }

    void test_model_rejects_quest_with_two_names() {
        game::data game = small_game();
        game.quests.push_back({10104, "Other Quest"});
        const std::string error = model_error(game);
        CHECK(error.find("10104") != std::string::npos && error.find("First Quest") != std::string::npos && error.find("Other Quest") != std::string::npos);
    }

    void test_model_rejects_missing_felyne_quest() {
        game::data game = small_game();
        std::erase_if(game.quests, [](const game::quest& quest) { return quest.id == 10302; });
        CHECK(model_error(game).find("10302") != std::string::npos);
    }

    // two records of one Guild Guard piece are merged, so they have to agree on price and upgrades
    void test_model_rejects_merged_records_with_other_upgrades() {
        game::data game = small_game();
        game.pieces.push_back(game.pieces.at(0));
        game.pieces.at(1).index = 1;
        CHECK(model_error(game).empty());
        game.pieces.at(1).upgrades.at(1).price = 63;
        CHECK(model_error(game).find("Leather Helm") != std::string::npos);
        game.pieces.at(1) = game.pieces.at(0);
        game.pieces.at(1).index = 1;
        game.pieces.at(1).price = 301;
        CHECK(model_error(game).find("Leather Helm") != std::string::npos);
    }

    // the sex check looks at the record on the list, not at the merged piece
    void test_model_checks_the_sex_of_the_listed_record() {
        game::data game = small_game();
        game.pieces.at(0).female = false;
        game.pieces.push_back(game.pieces.at(0));
        game.pieces.at(1).index = 1;
        game.pieces.at(1).male = false;
        game.pieces.at(1).female = true;
        game.felyne_pieces.push_back({game::piece_type::helmet, 1, 0, true});
        CHECK(model_error(game).empty());
        game.felyne_pieces.push_back({game::piece_type::helmet, 0, 0, true});
        CHECK(model_error(game).find("Leather Helm") != std::string::npos);
    }

    void test_model_rejects_felyne_piece_of_wrong_sex() {
        game::data game = small_game();
        game.pieces.at(0).female = false;
        game.felyne_pieces.push_back({game::piece_type::helmet, 0, 0, true});
        CHECK(model_error(game).find("Leather Helm") != std::string::npos);
        game.felyne_pieces.at(0) = {game::piece_type::helmet, 4, 0, false};
        CHECK(!model_error(game).empty());
    }

    void test_model_rejects_merged_weapon_recipes() {
        game::data game = small_game();
        // two forge recipes of one weapon would share the rows of Iron Ore, the table keys on weapon, item and kind
        game.weapon_recipes.push_back({false, 1, {{1, 5, true}, {2, 1}}});
        CHECK(model_error(game).find("Buster Sword") != std::string::npos);
    }

    void test_recipe_marks_are_read() {
        game::recipe materials = {{1, 2}, {3, 1}};
        CHECK(game::mark_keys(materials, 0, {0, 1, 0, 0}) == game::recipe_rule::keys);
        CHECK(!materials.at(0).key && materials.at(1).key);
        materials = {{1, 2}, {3, 1}};
        CHECK(game::mark_keys(materials, 1, {0, 0, 0, 0}) == game::recipe_rule::always);
        CHECK(game::mark_keys(materials, 2, {0, 0, 0, 0}) == game::recipe_rule::last_quest);
        CHECK(!materials.at(0).key && !materials.at(1).key);
    }

    void test_broken_recipe_marks_stop_the_import() {
        const auto stops = [](const int rule, const std::array<int, 4>& marks) {
            game::recipe materials = {{1, 2}, {3, 1}};
            return throws([&] { (void) game::mark_keys(materials, rule, marks); });
        };
        CHECK(stops(3, {0, 0, 0, 0})); // no such rule
        CHECK(stops(0, {2, 0, 0, 0})); // no such mark
        CHECK(stops(0, {1, 0, 1, 0})); // the third pair is empty
        CHECK(stops(0, {0, 0, 0, 0})); // nothing would ever show it
        CHECK(stops(1, {1, 0, 0, 0}));
        CHECK(stops(2, {0, 1, 0, 0}));
    }

    void test_model_rejects_merged_pieces_of_two_rules() {
        game::data game = small_game();
        // the same materials again are one variant, as with the merged Guild Guard pieces
        game.piece_recipes.push_back(game.piece_recipes.at(0));
        CHECK(model_error(game).empty());
        game.piece_recipes.at(1).materials = {{1, 2}, {3, 1, true}};
        CHECK(model_error(game).find("Leather Helm") != std::string::npos);
        game.piece_recipes.at(1) = {game::piece_type::helmet, 0, {{1, 2}, {3, 1}}, game::recipe_rule::always};
        CHECK(model_error(game).find("Leather Helm") != std::string::npos);
    }

    void test_schema_version_is_required() {
        const std::filesystem::path file = fresh_directory("schema version") / "old.sqlite3";
        common::sqlite_database database = common::sqlite_database::create_new(file);
        std::string message;
        try {
            db::controller::require_current_schema(database);
        }
        catch (const std::exception& error) {
            message = error.what();
        }
        // a file of an older setsmith-import has user_version 0, the hint says what to run
        CHECK(message.find("setsmith-import") != std::string::npos);
        // version 4 has no save keys, so a file of it has to be imported again
        database.execute("PRAGMA user_version = 4");
        message.clear();
        try {
            db::controller::require_current_schema(database);
        }
        catch (const std::exception& error) {
            message = error.what();
        }
        CHECK(message.find("setsmith-import") != std::string::npos);
        database.execute("PRAGMA user_version = " + std::to_string(common::SCHEMA_VERSION));
        bool accepted = true;
        try {
            db::controller::require_current_schema(database);
        }
        catch (const std::exception&) {
            accepted = false;
        }
        CHECK(accepted);
    }

    void test_failed_import_leaves_no_file() {
        const std::filesystem::path directory = fresh_directory("failed-import");
        const std::filesystem::path target = directory / "setsmith.sqlite3";
        std::ostringstream log;
        CHECK(throws([&] {
            output::run(target, {"CREATE TABLE T (ID INTEGER PRIMARY KEY)"}, {"INSERT INTO T VALUES (1)", "INSERT INTO T VALUES (1)"}, log);
        }));
        CHECK(!std::filesystem::exists(target));
        CHECK(!std::filesystem::exists(directory / "setsmith.sqlite3.new"));
    }

    void test_import_replaces_existing_file() {
        const std::filesystem::path directory = fresh_directory("replace-import");
        const std::filesystem::path target = directory / "setsmith.sqlite3";
        std::ostringstream log;
        output::run(target, {"CREATE TABLE A (ID INTEGER PRIMARY KEY)"}, {"INSERT INTO A VALUES (1)"}, log);
        // a failed run keeps the file of the earlier one
        CHECK(throws([&] { output::run(target, {"CREATE TABLE B (ID INTEGER PRIMARY KEY)"}, {"INSERT INTO NO_SUCH_TABLE VALUES (1)"}, log); }));
        {
            common::sqlite_database kept = common::sqlite_database::open_read_only(target);
            common::sqlite_statement count = kept.prepare("select count(*) from A");
            CHECK(count.step() && count.column_int(0) == 1);
        }
        output::run(target, {"CREATE TABLE B (ID INTEGER PRIMARY KEY)"}, {"INSERT INTO B VALUES (1)", "INSERT INTO B VALUES (2)"}, log);
        common::sqlite_database replaced = common::sqlite_database::open_read_only(target);
        common::sqlite_statement count = replaced.prepare("select count(*) from B");
        CHECK(count.step() && count.column_int(0) == 2);
        CHECK(throws([&] { (void) replaced.prepare("select count(*) from A"); }));
        CHECK(!std::filesystem::exists(directory / "setsmith.sqlite3.new"));
    }

    void test_sql_script_runs_in_sqlite() {
        const std::string script = output::script({"CREATE TABLE P (ID INTEGER PRIMARY KEY)", "CREATE TABLE C (ID INTEGER PRIMARY KEY, P_ID INTEGER NOT NULL REFERENCES P (ID))"},
                                                  {"INSERT INTO P VALUES (1)", "INSERT INTO C VALUES (1, 1)"});
        // the pragma has no effect inside a transaction, so it comes first
        CHECK(script.starts_with("PRAGMA foreign_keys = ON;\nBEGIN;\n"));
        CHECK(script.ends_with("COMMIT;\n"));
        const std::filesystem::path directory = fresh_directory("sql-script");
        common::sqlite_database created = common::sqlite_database::create_new(directory / "script.sqlite3");
        CHECK(!throws([&] { created.execute(script); }));
        common::sqlite_statement count = created.prepare("select count(*) from C");
        CHECK(count.step() && count.column_int(0) == 1);
    }

    template <typename T>
    concept has_skill_setter = requires(T value) { value.set_skills_with_points(std::map<int, int>{}); };

    template <typename T>
    concept has_threshold_setter = requires(T value) { value.set_skill_thresholds(std::vector<data_structures::skill_threshold>{}); };

    void test_game_data_cannot_change() {
        // the threads share the loaded pieces, so nothing may change them after loading
        CHECK(!has_skill_setter<data_structures::armor_piece>);
        CHECK(!has_skill_setter<data_structures::decoration>);
        CHECK(!has_threshold_setter<data_structures::skill_with_thresholds>);
    }

    void test_path_text_is_utf8() {
        CHECK(util::string_tools::path_text(std::filesystem::path(u8"Jo\u017Ee/setsmith.sqlite3")) == "Jo\xC5\xBE" "e/setsmith.sqlite3");
        CHECK(util::string_tools::path_text(std::filesystem::path()).empty());
    }

    void test_split_option() {
        CHECK(util::string_tools::split_option("--db=/x/a=b.sqlite3") == (std::pair<std::string, std::optional<std::string>>{"--db", "/x/a=b.sqlite3"}));
        CHECK(util::string_tools::split_option("--db") == (std::pair<std::string, std::optional<std::string>>{"--db", std::nullopt}));
        // an empty value is still a value, the caller rejects it
        CHECK(util::string_tools::split_option("--db=") == (std::pair<std::string, std::optional<std::string>>{"--db", ""}));
    }

    void test_strictest_threshold_ignores_input_order() {
        const data_structures::skill_threshold positive(1, 10, "Guts", 10);
        const data_structures::skill_threshold negative(1, 11, "Guts -1", -10);
        // equal strength from both sides, the positive one wins whatever comes first
        CHECK(search_logic::strictest_threshold_per_skill({negative, positive}).at(0).get_value() == 10);
        CHECK(search_logic::strictest_threshold_per_skill({positive, negative}).at(0).get_value() == 10);
    }

    void test_failed_rename_leaves_no_file() {
        const std::filesystem::path directory = fresh_directory("failed-rename");
        // a directory that is not empty cannot be replaced by a file
        const std::filesystem::path target = directory / "setsmith.sqlite3";
        std::filesystem::create_directories(target / "in-the-way");
        std::ostringstream log;
        CHECK(throws([&] { output::run(target, {"CREATE TABLE T (ID INTEGER PRIMARY KEY)"}, {"INSERT INTO T VALUES (1)"}, log); }));
        CHECK(!std::filesystem::exists(directory / "setsmith.sqlite3.new"));
    }

    // a database whose program was killed while it wrote: some pages are new and the journal beside it has the old ones
    void leave_half_written(const std::filesystem::path& target) {
        const std::filesystem::path whole = std::filesystem::path(target).concat(".whole");
        common::sqlite_database writer = common::sqlite_database::create_new(whole);
        writer.execute("CREATE TABLE T (ID INTEGER PRIMARY KEY, TEXT)");
        writer.execute("WITH RECURSIVE N(I) AS (SELECT 1 UNION ALL SELECT I + 1 FROM N WHERE I < 2000) INSERT INTO T SELECT I, 'old' || hex(randomblob(40)) FROM N");
        // with little memory the pages go to the file before the end
        writer.execute("PRAGMA cache_size = 1");
        writer.execute("BEGIN");
        writer.execute("UPDATE T SET TEXT = 'new' || hex(randomblob(40))");
        std::filesystem::copy_file(whole, target);
        std::filesystem::copy_file(std::filesystem::path(whole).concat("-journal"), std::filesystem::path(target).concat("-journal"));
    }

    void test_half_written_database_is_taken_back() {
        const std::filesystem::path target = fresh_directory("half-written") / "setsmith.sqlite3";
        leave_half_written(target);
        const common::sqlite_database database = common::sqlite_database::open_read_only(target);
        common::sqlite_statement count = database.prepare("select count(*) from T where TEXT like 'old%'");
        CHECK(count.step() && count.column_int(0) == 2000);
        CHECK(!std::filesystem::exists(std::filesystem::path(target).concat("-journal")));
    }

    void test_import_over_a_half_written_database() {
        const std::filesystem::path target = fresh_directory("import-half-written") / "setsmith.sqlite3";
        leave_half_written(target);
        std::ostringstream log;
        const std::vector<std::string> structure = {"CREATE TABLE NEXT (ID INTEGER PRIMARY KEY)"};
        // one that fails leaves the old one whole
        CHECK(throws([&] { output::run(target, structure, {"INSERT INTO NO_SUCH_TABLE VALUES (1)"}, log); }));
        output::run(target, structure, {"INSERT INTO NEXT VALUES (1)"}, log);
        CHECK(!std::filesystem::exists(std::filesystem::path(target).concat("-journal")));
        // neither the reader nor a writer puts old pages into the new one
        {
            const common::sqlite_database read = common::sqlite_database::open_read_only(target);
            common::sqlite_statement count = read.prepare("select count(*) from NEXT");
            CHECK(count.step() && count.column_int(0) == 1);
        }
        {
            const common::sqlite_database written = common::sqlite_database::open_for_writing(target);
            common::sqlite_statement whole = written.prepare("PRAGMA integrity_check");
            CHECK(whole.step() && whole.column_text(0) == "ok");
        }
        // a database that is no database at all does not stop the import
        std::ofstream(target, std::ios::binary) << "no database";
        std::ofstream(std::filesystem::path(target).concat("-journal"), std::ios::binary) << "no journal";
        output::run(target, structure, {"INSERT INTO NEXT VALUES (1)"}, log);
        CHECK(!std::filesystem::exists(std::filesystem::path(target).concat("-journal")));
    }

    void test_stale_journal_is_removed() {
        const std::filesystem::path directory = fresh_directory("stale-journal");
        const std::filesystem::path target = directory / "setsmith.sqlite3";
        // what a killed run leaves behind next to the file it was building
        std::ofstream(directory / "setsmith.sqlite3.new", std::ios::binary) << "half";
        std::ofstream(directory / "setsmith.sqlite3.new-journal", std::ios::binary) << "stale journal of a killed run";
        std::ostringstream log;
        output::run(target, {"CREATE TABLE T (ID INTEGER PRIMARY KEY)"}, {"INSERT INTO T VALUES (1)"}, log);
        CHECK(!std::filesystem::exists(directory / "setsmith.sqlite3.new-journal"));
        common::sqlite_database written = common::sqlite_database::open_read_only(target);
        common::sqlite_statement count = written.prepare("select count(*) from T");
        CHECK(count.step() && count.column_int(0) == 1);
    }

    // the trees of Bone Katana "Wolf" and Severed Roar as the game has them
    data_structures::weapon_tree small_weapon_tree() {
        using data_structures::material_amount;
        using data_structures::step_kind;
        std::vector<data_structures::weapon> weapons = {
            {13, "Bone Katana \"Wolf\"", false, 3500, 0, data_structures::weapon_class::long_sword},
            {28, "Bone Blade", false, 1000, 0, data_structures::weapon_class::great_sword},
            {29, "Bone Blade+", false, 1700, 0, data_structures::weapon_class::great_sword},
            {48, "Bone", false, 1000, 0, data_structures::weapon_class::long_sword},
            {479, "Large Bone", false, 1700, 0, data_structures::weapon_class::great_sword},
            {735, "Severed Roar", false, 500, 0, data_structures::weapon_class::long_sword}
        };
        std::vector<std::pair<int, int>> upgrades = {{28, 29}, {29, 13}, {48, 479}, {479, 13}};
        std::map<std::pair<int, step_kind>, std::vector<material_amount>> materials;
        materials[{28, step_kind::forge}] = {{281, "Sm Monster Bone", 3}};
        materials[{29, step_kind::upgrade}] = {{281, "Sm Monster Bone", 3}};
        materials[{48, step_kind::forge}] = {{292, "Bone", 2}};
        materials[{479, step_kind::upgrade}] = {{289, "Mystery Bone", 2}, {294, "Brute Bone", 2}};
        materials[{13, step_kind::forge}] = {{204, "Machalite Ore", 3}, {281, "Sm Monster Bone", 4}, {345, "Giadrome Claw", 2}, {353, "Velocidrome Hide", 2}};
        materials[{13, step_kind::upgrade}] = {{282, "Med Monster Bone", 2}, {348, "Velociprey Fang", 5}, {351, "Velociprey Hide", 5}};
        materials[{735, step_kind::ticket}] = {{207, "Eltalite Ore", 10}, {596, "HvnlyTigrexScale", 1}, {608, "Tigrex Skull Shl", 2}, {939, "Magazine Ticket", 4}};
        return {std::move(weapons), std::move(upgrades), std::move(materials), {28}};
    }

    // item id and amount of every material, in the order the cost gives them
    std::vector<std::pair<int, int>> amounts(const std::vector<data_structures::material_amount>& materials) {
        std::vector<std::pair<int, int>> result;
        for (const data_structures::material_amount& material : materials) {
            result.emplace_back(material.get_item_id(), material.get_amount());
        }
        return result;
    }

    void weapon_starts_follow_the_data() {
        using data_structures::step_kind;
        const data_structures::weapon_tree tree = small_weapon_tree();
        CHECK(tree.starts_of(28) == std::vector<step_kind>({step_kind::forge, step_kind::felyne}));
        CHECK(tree.starts_of(13) == std::vector<step_kind>({step_kind::forge}));
        CHECK(tree.starts_of(735) == std::vector<step_kind>({step_kind::ticket}));
        // only upgraded into
        CHECK(tree.starts_of(29).empty());
        CHECK(throws([&] { (void) tree.starts_of(9999); }));
    }

    void decoration_costs_by_variant() {
        using data_structures::material_amount;
        const data_structures::decoration_costs costs({{1, "Attack Jewel"}, {2, "Turtle Jewel"}, {3, "Priceless Jewel"}, {4, "Cheap Jewel"}},
                                                      {{1, 400}, {2, 750}, {4, 1}},
                                                      {{{1, 0}, {{100, "Ore", 2}}}, {{2, 0}, {{101, "Scale", 1}}}, {{2, 1}, {{102, "Shell", 3}}},
                                                       {{3, 0}, {{100, "Ore", 1}}}, {{4, 0}, {{100, "Ore", 1}}}});
        CHECK(costs.name_of(2) == "Turtle Jewel");
        CHECK(costs.variants_of(2) == std::vector<int>({0, 1}));
        CHECK(costs.variants_of(1) == std::vector<int>({0}));
        CHECK(costs.recipe(2, 1).size() == 1 && costs.recipe(2, 1).front().get_item_id() == 102 && costs.recipe(2, 1).front().get_amount() == 3);
        // the smithy charges half the item price, at least 1, the same for every recipe
        CHECK(costs.price_of(1, 0) == std::optional<std::uint32_t>(200));
        CHECK(costs.price_of(2, 0) == std::optional<std::uint32_t>(375));
        CHECK(costs.price_of(2, 1) == std::optional<std::uint32_t>(375));
        CHECK(costs.price_of(4, 0) == std::optional<std::uint32_t>(1));
        CHECK(costs.price_of(3, 0) == std::nullopt);
        CHECK(throws([&] { (void) costs.name_of(9); }));
        CHECK(throws([&] { (void) costs.variants_of(9); }));
        CHECK(throws([&] { (void) costs.recipe(2, 5); }));
        CHECK(throws([&] { (void) costs.price_of(2, 5); }));
    }

    void test_weapon_chains_follow_every_parent() {
        const data_structures::weapon_tree tree = small_weapon_tree();
        CHECK((tree.chains_to(13) == std::vector<std::vector<int>>{{28, 29, 13}, {48, 479, 13}}));
        CHECK((tree.chains_to(28) == std::vector<std::vector<int>>{{28}}));
        CHECK(throws([&] { (void) tree.chains_to(1); }));
    }

    // the smithy asks for half the stored price, FUN_09aa1540 and FUN_09aa1568
    void test_weapon_cost_from_forge() {
        const data_structures::weapon_cost cost = small_weapon_tree().cost({28, 29, 13}, 0, data_structures::step_kind::forge);
        CHECK(cost.get_total_price() == 3100);
        CHECK(cost.get_steps().size() == 3);
        CHECK(cost.get_steps().at(0).get_kind() == data_structures::step_kind::forge);
        CHECK(cost.get_steps().at(1).get_kind() == data_structures::step_kind::upgrade);
        CHECK(cost.get_steps().at(2).get_kind() == data_structures::step_kind::upgrade);
        CHECK(cost.get_steps().at(0).get_price() == 500);
        CHECK(cost.get_steps().at(1).get_price() == 850);
        CHECK(cost.get_steps().at(2).get_price() == 1750);
        CHECK((amounts(cost.get_total_materials()) == std::vector<std::pair<int, int>>{{281, 6}, {282, 2}, {348, 5}, {351, 5}}));
    }

    void test_weapon_cost_from_owned() {
        const data_structures::weapon_cost cost = small_weapon_tree().cost({28, 29, 13}, 1, data_structures::step_kind::owned);
        CHECK(cost.get_total_price() == 1750);
        CHECK(cost.get_steps().size() == 2);
        CHECK(cost.get_steps().at(0).get_weapon().get_id() == 29);
        CHECK(cost.get_steps().at(0).get_kind() == data_structures::step_kind::owned);
        CHECK(cost.get_steps().at(0).get_price() == 0);
        CHECK(cost.get_steps().at(0).get_materials().empty());
        CHECK(cost.get_steps().at(1).get_weapon().get_id() == 13);
        CHECK((amounts(cost.get_total_materials()) == std::vector<std::pair<int, int>>{{282, 2}, {348, 5}, {351, 5}}));
    }

    void test_weapon_cost_forging_midway() {
        const data_structures::weapon_cost cost = small_weapon_tree().cost({28, 29, 13}, 2, data_structures::step_kind::forge);
        CHECK(cost.get_total_price() == 1750);
        CHECK((amounts(cost.get_total_materials()) == std::vector<std::pair<int, int>>{{204, 3}, {281, 4}, {345, 2}, {353, 2}}));
    }

    void test_weapon_cost_owned_target() {
        const data_structures::weapon_cost cost = small_weapon_tree().cost({48, 479, 13}, 2, data_structures::step_kind::owned);
        CHECK(cost.get_total_price() == 0);
        CHECK(cost.get_steps().size() == 1);
        CHECK(cost.get_total_materials().empty());
    }

    void test_weapon_cost_counts_bought_steps() {
        CHECK(small_weapon_tree().cost({28, 29, 13}, 0, data_structures::step_kind::forge).get_bought_step_count() == 3);
        CHECK(small_weapon_tree().cost({28, 29, 13}, 1, data_structures::step_kind::owned).get_bought_step_count() == 1);
        CHECK(small_weapon_tree().cost({48, 479, 13}, 2, data_structures::step_kind::owned).get_bought_step_count() == 0);
    }

    void test_weapon_cost_with_ticket() {
        const data_structures::weapon_cost cost = small_weapon_tree().cost({735}, 0, data_structures::step_kind::ticket);
        CHECK(cost.get_total_price() == 250);
        CHECK((amounts(cost.get_total_materials()) == std::vector<std::pair<int, int>>{{207, 10}, {596, 1}, {608, 2}, {939, 4}}));
    }

    // the message of the rejection, empty when the path is accepted
    std::string rejection(const std::vector<int>& chain, const std::size_t start_index, const data_structures::step_kind start) {
        try {
            (void) small_weapon_tree().cost(chain, start_index, start);
        }
        catch (const std::invalid_argument& error) {
            return error.what();
        }
        return "";
    }

    void test_weapon_cost_rejects_impossible_start() {
        using data_structures::step_kind;
        CHECK(rejection({28, 29, 13}, 1, step_kind::forge) == "Bone Blade+ cannot be forged");
        CHECK(rejection({28, 29, 13}, 0, step_kind::ticket) == "Bone Blade has no ticket recipe");
        CHECK(rejection({28, 29, 13}, 0, step_kind::upgrade) == "A path cannot start with an upgrade");
        CHECK(rejection({28, 29, 13}, 3, step_kind::owned) == "The start lies outside the chain");
        CHECK(rejection({28, 13}, 0, step_kind::forge) == "Bone Blade does not upgrade into Bone Katana \"Wolf\"");
    }

    // the upgrade recipe belongs to the weapon it leads to, not to the one it starts from
    void test_weapon_upgrade_step_same_from_every_parent() {
        const data_structures::weapon_cost from_bone_blade = small_weapon_tree().cost({28, 29, 13}, 1, data_structures::step_kind::owned);
        const data_structures::weapon_cost from_large_bone = small_weapon_tree().cost({48, 479, 13}, 1, data_structures::step_kind::owned);
        CHECK(from_bone_blade.get_steps().at(1).get_price() == from_large_bone.get_steps().at(1).get_price());
        CHECK((amounts(from_bone_blade.get_steps().at(1).get_materials()) == std::vector<std::pair<int, int>>{{282, 2}, {348, 5}, {351, 5}}));
        CHECK(amounts(from_large_bone.get_steps().at(1).get_materials()) == amounts(from_bone_blade.get_steps().at(1).get_materials()));
    }

    // the game lets Ultimus Heaven&Earth and Azure Ogre Sword upgrade into each other
    void test_weapon_chains_skip_a_cycle() {
        const data_structures::weapon_tree tree({{199, "Blue Ogre Sword", false, 170000, 0, data_structures::weapon_class::dual_blades},
                                                 {258, "Dual Dragon Ultimus", false, 180000, 0, data_structures::weapon_class::dual_blades},
                                                 {357, "Ultimus Heaven&Earth", false, 200000, 0, data_structures::weapon_class::dual_blades},
                                                 {453, "Azure Ogre Sword", false, 190000, 0, data_structures::weapon_class::dual_blades}},
                                                {{199, 453}, {258, 357}, {357, 453}, {453, 357}}, {}, {});
        CHECK((tree.chains_to(357) == std::vector<std::vector<int>>{{258, 357}, {199, 453, 357}}));
        CHECK((tree.chains_to(453) == std::vector<std::vector<int>>{{199, 453}, {258, 357, 453}}));
    }

    void test_drawn_weapon_costs_the_stone_and_a_flat_price() {
        using data_structures::step_kind;
        const data_structures::weapon_tree tree({{3, "Buster Sword", false, 1500, 0, data_structures::weapon_class::great_sword},
                                                 {44, "Rusted Great Sword", false, 5000, 0, data_structures::weapon_class::great_sword},
                                                 {45, "Tarnished Great Sword", false, 10000, 0, data_structures::weapon_class::great_sword}},
                                                {{44, 45}}, {{{3, step_kind::forge}, {{204, "Iron Ore", 2}}}}, {},
                                                {{3, {820, "Flat Ruststone", 1}, 70}, {44, {820, "Flat Ruststone", 1}, 5}});
        CHECK(tree.starts_of(3) == std::vector<step_kind>({step_kind::forge, step_kind::draw}));
        CHECK(tree.starts_of(44) == std::vector<step_kind>({step_kind::draw}));
        CHECK(tree.starts_of(45).empty());
        const data_structures::weapon_cost cost = tree.cost({44, 45}, 0, step_kind::draw);
        CHECK(cost.get_steps().front().get_price() == 1000 && cost.get_total_price() == 6000);
        CHECK(amounts(cost.get_total_materials()) == (std::vector<std::pair<int, int>>{{820, 1}}));
        CHECK(throws([&] { (void) tree.cost({44, 45}, 1, step_kind::draw); }));
        CHECK(tree.draw_of(44)->get_chance() == 5 && !tree.draw_of(45).has_value());
        // the rarest first
        const std::vector<data_structures::weapon_draw> drawn = tree.draws_from(820);
        CHECK(drawn.size() == 2 && drawn.at(0).get_weapon_id() == 44 && drawn.at(1).get_weapon_id() == 3);
        CHECK(tree.draws_from(204).empty());
    }

    void test_weapon_find_ignores_case() {
        const data_structures::weapon_tree tree = small_weapon_tree();
        const std::optional<data_structures::weapon> wolf = tree.find("bone katana \"wolf\"");
        CHECK(wolf.has_value() && wolf->get_id() == 13);
        CHECK(!tree.find("Bone Sword").has_value());
        CHECK(tree.get_weapons().size() == 6 && tree.get_weapons().front().get_id() == 13);
    }

    // a blade weapon with a bowgun class would be refitted like a bowgun
    void test_weapon_tree_rejects_class_of_other_kind() {
        const std::filesystem::path directory = fresh_directory("weapon-class");
        common::sqlite_database database = common::sqlite_database::create_new(directory / "weapons.sqlite3");
        database.execute("CREATE TABLE WEAPON (ID INTEGER PRIMARY KEY, NAME TEXT, RANGED BOOLEAN, PRICE INTEGER, DECORATION_SLOTS INTEGER, CLASS INTEGER);"
                         "INSERT INTO WEAPON VALUES (1, 'Iron Katana', 0, 1000, 0, 5);");
        std::string message;
        try {
            (void) db::controller::load_weapon_tree(database, 0);
        }
        catch (const std::exception& error) {
            message = error.what();
        }
        CHECK(message.find("Iron Katana") != std::string::npos);
        database.execute("UPDATE WEAPON SET RANGED = 1, CLASS = 7");
        message.clear();
        try {
            (void) db::controller::load_weapon_tree(database, 0);
        }
        catch (const std::exception& error) {
            message = error.what();
        }
        CHECK(message.find("Iron Katana") != std::string::npos);
    }

    void test_felyne_quest_from_id() {
        using data_structures::felyne_quest;
        const felyne_quest leader(10104, "a");
        CHECK(leader.get_id() == 10104 && leader.get_name() == "a");
        CHECK(leader.get_star_level() == 2 && leader.get_position() == 4);
        CHECK(felyne_quest(10302, "b").get_star_level() == 4 && felyne_quest(10302, "b").get_position() == 2);
        CHECK(felyne_quest(10501, "c").get_star_level() == 6 && felyne_quest(10501, "c").get_position() == 1);
        CHECK(throws([] { (void) felyne_quest(10100, "d"); }));
        CHECK(throws([] { (void) felyne_quest(20104, "e"); }));
        CHECK(throws([] { (void) felyne_quest(10000, "f"); }));
    }

    void test_load_felyne_quest() {
        const std::filesystem::path directory = fresh_directory("felyne-quest");
        common::sqlite_database database = common::sqlite_database::create_new(directory / "quests.sqlite3");
        database.execute("CREATE TABLE QUESTS (ID INTEGER PRIMARY KEY, NAME TEXT NOT NULL);"
                         "INSERT INTO QUESTS VALUES (10104, 'First Quest'), (10302, 'Second Quest'), (10501, 'Third Quest'), (10204, 'Other Quest');");
        CHECK(!db::controller::load_felyne_quest(database, 0).has_value());
        const std::optional<data_structures::felyne_quest> second = db::controller::load_felyne_quest(database, 2);
        CHECK(second.has_value() && second->get_id() == 10302 && second->get_name() == "Second Quest" && second->get_star_level() == 4);
        CHECK(db::controller::load_felyne_quest(database, 3)->get_name() == "Third Quest");
        CHECK(throws([&] { (void) db::controller::load_felyne_quest(database, -1); }));
        CHECK(throws([&] { (void) db::controller::load_felyne_quest(database, 4); }));
        database.execute("DELETE FROM QUESTS WHERE ID = 10104");
        CHECK(throws([&] { (void) db::controller::load_felyne_quest(database, 1); }));
    }

    // the SQLite code travels with the error, the text stays as before
    void test_sqlite_error_keeps_code() {
        const std::filesystem::path directory = fresh_directory("sqlite_error");
        const std::filesystem::path text = directory / "text.sqlite3";
        std::ofstream(text) << std::string(4096, 'x');
        bool caught = false;
        try {
            common::sqlite_database database = common::sqlite_database::open_read_only(text);
            common::sqlite_statement query = database.prepare("PRAGMA user_version");
            (void) query.step();
        }
        catch (const common::sqlite_error& error) {
            caught = true;
            CHECK(error.get_primary_code() == SQLITE_NOTADB);
            CHECK(std::string(error.what()).contains("file is not a database"));
        }
        CHECK(caught);
        caught = false;
        try {
            (void) common::sqlite_database::open_read_only(directory / "none.sqlite3");
        }
        catch (const common::sqlite_error& error) {
            caught = true;
            CHECK(error.get_primary_code() == SQLITE_CANTOPEN);
        }
        CHECK(caught);
        caught = false;
        common::sqlite_database created = common::sqlite_database::create_new(directory / "created.sqlite3");
        try {
            created.execute("select * from NO_SUCH_TABLE");
        }
        catch (const common::sqlite_error& error) {
            caught = true;
            CHECK(error.get_primary_code() == SQLITE_ERROR);
        }
        CHECK(caught);
        // an existing file for create_new is no SQLite error
        bool plain = false;
        try {
            (void) common::sqlite_database::create_new(text);
        }
        catch (const common::sqlite_error&) {
        }
        catch (const std::runtime_error&) {
            plain = true;
        }
        CHECK(plain);
    }

    void test_foreign_keys_are_enforced() {
        const std::filesystem::path directory = fresh_directory("foreign-keys");
        common::sqlite_database created = common::sqlite_database::create_new(directory / "keys.sqlite3");
        created.execute("CREATE TABLE P (ID INTEGER PRIMARY KEY); CREATE TABLE C (ID INTEGER PRIMARY KEY, P_ID INTEGER NOT NULL REFERENCES P (ID));");
        CHECK(throws([&] { created.execute("INSERT INTO C VALUES (1, 7)"); }));
    }
    data_structures::armor_costs small_armor_costs() {
        using data_structures::material_amount;
        using data_structures::step_kind;
        std::vector<data_structures::armor_price> prices = {{1, "Leather Helm", 300, 2}, {2, "Bone Mail", 1000, 10}, {3, "Silence Piercing", 0, 1}};
        std::map<std::tuple<int, step_kind, int>, std::vector<material_amount>> recipes;
        recipes[{1, step_kind::forge, 0}] = {{100, "Raw Leather", 2}};
        recipes[{2, step_kind::forge, 0}] = {{281, "Sm Monster Bone", 3}};
        recipes[{2, step_kind::forge, 1}] = {{292, "Bone", 5}, {281, "Sm Monster Bone", 1}};
        recipes[{2, step_kind::ticket, 0}] = {{939, "Magazine Ticket", 1}};
        recipes[{3, step_kind::forge, 0}] = {{1, "Iron Ore", 1}};
        std::map<int, std::vector<data_structures::armor_upgrade_step>> upgrades;
        for (const game::upgrade_step& step : game::upgrade_steps(300, {6, 11, 14, 14, 19, 19, 28}, upgrade_classes())) {
            upgrades[1].emplace_back(step.level, step.price, material_amount(step.item_index, "Sphere " + std::to_string(step.item_index), step.amount), step.extended);
        }
        return {std::move(prices), std::move(recipes), std::move(upgrades), {1}};
    }

    void test_armor_ways_list_every_recipe() {
        using data_structures::piece_choice;
        using data_structures::step_kind;
        const data_structures::armor_costs costs = small_armor_costs();
        CHECK((costs.ways_to_get(2) == std::vector<piece_choice>{{2, step_kind::forge, 0}, {2, step_kind::forge, 1}, {2, step_kind::ticket, 0}}));
        CHECK((costs.ways_to_get(1) == std::vector<piece_choice>{{1, step_kind::forge, 0}, {1, step_kind::felyne, 0}}));
        CHECK((costs.ways_to_get(3) == std::vector<piece_choice>{{3, step_kind::forge, 0}}));
    }

    void test_armor_cost_of_each_way() {
        using data_structures::step_kind;
        const data_structures::armor_costs costs = small_armor_costs();
        const data_structures::piece_cost forged = costs.cost_of({1, step_kind::forge, 0});
        CHECK(forged.get_price() == 150 && (amounts(forged.get_materials()) == std::vector<std::pair<int, int>>{{100, 2}}));
        const data_structures::piece_cost bought = costs.cost_of({1, step_kind::felyne, 0});
        CHECK(bought.get_price() == 300 && bought.get_materials().empty());
        const data_structures::piece_cost owned = costs.cost_of({1, step_kind::owned, 0});
        CHECK(owned.get_price() == 0 && owned.get_materials().empty());
        const data_structures::piece_cost second = costs.cost_of({2, step_kind::forge, 1});
        CHECK(second.get_price() == 500 && (amounts(second.get_materials()) == std::vector<std::pair<int, int>>{{292, 5}, {281, 1}}));
        CHECK((amounts(costs.cost_of({2, step_kind::forge, 0}).get_materials()) == std::vector<std::pair<int, int>>{{281, 3}}));
        CHECK(costs.cost_of({2, step_kind::ticket, 0}).get_price() == 500);
        CHECK(costs.cost_of({3, step_kind::forge, 0}).get_price() == 0);
    }

    std::string armor_rejection(const data_structures::piece_choice& choice) {
        try {
            (void) small_armor_costs().cost_of(choice);
        }
        catch (const std::invalid_argument& error) {
            return error.what();
        }
        return "";
    }

    void test_armor_cost_rejects_impossible_way() {
        using data_structures::step_kind;
        CHECK(armor_rejection({2, step_kind::felyne, 0}) == "Bone Mail is not sold by the Felyne");
        CHECK(armor_rejection({1, step_kind::forge, 1}) == "Leather Helm has no forge recipe 1");
        CHECK(armor_rejection({1, step_kind::ticket, 0}) == "Leather Helm has no ticket recipe 0");
        CHECK(!armor_rejection({1, step_kind::upgrade, 0}).empty());
        CHECK(!armor_rejection({9, step_kind::owned, 0}).empty());
    }

    void test_armor_upgrade_from_level() {
        const data_structures::armor_costs costs = small_armor_costs();
        const data_structures::armor_upgrade plain = costs.upgrade_of(1, 0, false);
        CHECK(plain.get_steps().size() == 18 && plain.get_total_price() == 6322);
        CHECK(plain.get_defence() == 2 && plain.get_max_defence() == 38);
        CHECK((amounts(plain.get_total_materials()) == std::vector<std::pair<int, int>>{{223, 5}, {224, 5}, {225, 3}, {227, 5}}));
        const data_structures::armor_upgrade extended = costs.upgrade_of(1, 0, true);
        CHECK(extended.get_steps().size() == 27 && extended.get_total_price() == 24592 && extended.get_max_defence() == 56);
        const data_structures::armor_upgrade from_ten = costs.upgrade_of(1, 10, false);
        CHECK(from_ten.get_steps().size() == 8 && from_ten.get_defence() == 22 && from_ten.get_steps().front().get_level() == 11);
        const data_structures::armor_upgrade done = costs.upgrade_of(1, 18, false);
        CHECK(done.get_steps().empty() && done.get_defence() == 38 && done.get_total_price() == 0);
        std::string message;
        try {
            (void) costs.upgrade_of(1, 20, false);
        }
        catch (const std::invalid_argument& error) {
            message = error.what();
        }
        CHECK(message == "Leather Helm cannot be at level 20, its highest is 18");
        CHECK(!throws([&] { (void) costs.upgrade_of(1, 20, true); }));
        CHECK(throws([&] { (void) costs.upgrade_of(1, -1, true); }));
        CHECK(throws([&] { (void) costs.upgrade_of(9, 0, true); }));
        // a piece without steps stays at its defence
        const data_structures::armor_upgrade none = costs.upgrade_of(3, 0, true);
        CHECK(none.get_steps().empty() && none.get_max_defence() == 1);
    }

    void test_armor_set_cost_skips_owned() {
        using data_structures::step_kind;
        const data_structures::armor_set_cost set = small_armor_costs().cost({{1, step_kind::owned, 0}, {2, step_kind::forge, 1}, {3, step_kind::forge, 0}});
        CHECK(set.get_pieces().size() == 3);
        CHECK(set.get_total_price() == 500);
        CHECK((amounts(set.get_total_materials()) == std::vector<std::pair<int, int>>{{1, 1}, {281, 1}, {292, 5}}));
    }

    using data_structures::bowgun_attachment;
    using data_structures::bowgun_refit;
    using data_structures::bowgun_refit_action;
    using data_structures::bowgun_refit_cost;
    using data_structures::bowgun_state;
    using data_structures::weapon_class;

    // prices of bowguns as the database holds them, the costs are the ones the game showed
    const data_structures::weapon bone_shooter(1, "Bone Shooter", true, 1400, 0, weapon_class::heavy_bowgun);
    const data_structures::weapon raven_heirloom(2, "Raven Heirloom", true, 9600, 0, weapon_class::heavy_bowgun);
    const data_structures::weapon ladybug_cannon(3, "Ladybug Cannon", true, 4000, 0, weapon_class::heavy_bowgun);
    const data_structures::weapon shooters_barrel(4, "Shooter's Barrel", true, 900, 0, weapon_class::light_bowgun);
    const data_structures::weapon chronos_grenade(5, "Chronos Grenade", true, 6850, 0, weapon_class::light_bowgun);

    void test_bowgun_refit_level_ups() {
        const bowgun_refit_cost all = bowgun_refit::cost(bone_shooter, bowgun_state(), bowgun_state(4, {}));
        CHECK(all.get_steps().size() == 4 && all.get_price() == 3920);
        CHECK(all.get_steps().at(0).get_action() == bowgun_refit_action::level_up && all.get_steps().at(0).get_stage_after() == 1 && all.get_steps().at(0).get_price() == 280);
        CHECK(all.get_steps().at(1).get_price() == 420 && all.get_steps().at(2).get_price() == 1120);
        CHECK(all.get_steps().at(3).get_action() == bowgun_refit_action::level_up && all.get_steps().at(3).get_stage_after() == 4 && all.get_steps().at(3).get_price() == 2100);
        CHECK(!all.get_steps().at(3).get_attachment().has_value());
    }

    void test_bowgun_refit_attachments() {
        CHECK(bowgun_refit::cost(bone_shooter, bowgun_state(), bowgun_state(0, {bowgun_attachment::shield})).get_price() == 420);
        CHECK(bowgun_refit::cost(bone_shooter, bowgun_state(), bowgun_state(0, {bowgun_attachment::power_barrel})).get_price() == 420);
        CHECK(bowgun_refit::cost(bone_shooter, bowgun_state(), bowgun_state(0, {bowgun_attachment::zoom_scope})).get_price() == 140);
        // menu order: level ups, then shield, then zoom scope
        const bowgun_refit_cost full = bowgun_refit::cost(bone_shooter, bowgun_state(), bowgun_state(4, {bowgun_attachment::zoom_scope, bowgun_attachment::shield}));
        CHECK(full.get_steps().size() == 6 && full.get_price() == 4480);
        CHECK(full.get_steps().at(4).get_action() == bowgun_refit_action::attach && full.get_steps().at(4).get_attachment() == bowgun_attachment::shield);
        CHECK(full.get_steps().at(4).get_stage_after() == 4 && full.get_steps().at(4).get_price() == 420);
        CHECK(full.get_steps().at(5).get_attachment() == bowgun_attachment::zoom_scope && full.get_steps().at(5).get_price() == 140);
    }

    // the game removes the opposite attachment along with the install and charges nothing for it
    void test_bowgun_refit_opposite_attachment_removes_for_free() {
        const bowgun_refit_cost silencer = bowgun_refit::cost(shooters_barrel, bowgun_state(1, {bowgun_attachment::long_barrel}), bowgun_state(1, {bowgun_attachment::silencer}));
        CHECK(silencer.get_steps().size() == 1 && silencer.get_price() == 270);
        CHECK(silencer.get_steps().at(0).get_action() == bowgun_refit_action::attach && silencer.get_steps().at(0).get_attachment() == bowgun_attachment::silencer);
        const bowgun_refit_cost barrel = bowgun_refit::cost(ladybug_cannon, bowgun_state(2, {bowgun_attachment::shield, bowgun_attachment::zoom_scope}),
                                                            bowgun_state(2, {bowgun_attachment::power_barrel, bowgun_attachment::zoom_scope}));
        CHECK(barrel.get_steps().size() == 1 && barrel.get_price() == 1200);
    }

    void test_bowgun_refit_removals() {
        const bowgun_refit_cost bare = bowgun_refit::cost(raven_heirloom, bowgun_state(2, {bowgun_attachment::power_barrel, bowgun_attachment::zoom_scope}), bowgun_state(2, {}));
        CHECK(bare.get_steps().size() == 2 && bare.get_price() == 20);
        CHECK(bare.get_steps().at(0).get_action() == bowgun_refit_action::remove && bare.get_steps().at(0).get_attachment() == bowgun_attachment::power_barrel);
        CHECK(bare.get_steps().at(1).get_action() == bowgun_refit_action::remove && bare.get_steps().at(1).get_attachment() == bowgun_attachment::zoom_scope);
        CHECK(bare.get_steps().at(1).get_stage_after() == 2);
    }

    void test_bowgun_refit_same_state_is_free() {
        const bowgun_state kept(4, {bowgun_attachment::silencer, bowgun_attachment::zoom_scope});
        const bowgun_refit_cost none = bowgun_refit::cost(chronos_grenade, kept, kept);
        CHECK(none.get_steps().empty() && none.get_price() == 0);
    }

    void test_bowgun_refit_rejects_invalid_states() {
        const auto rejects = [](const data_structures::weapon& bowgun, const bowgun_state& from, const bowgun_state& to) {
            return throws([&] { (void) bowgun_refit::cost(bowgun, from, to); });
        };
        // a state the game never holds stops when it is made, whatever the bowgun
        CHECK(throws([] { (void) bowgun_state(0, {bowgun_attachment::silencer, bowgun_attachment::long_barrel}); }));
        CHECK(throws([] { (void) bowgun_state(0, {bowgun_attachment::shield, bowgun_attachment::power_barrel}); }));
        CHECK(throws([] { (void) bowgun_state(5, {}); }));
        CHECK(throws([] { (void) bowgun_state(-1, {}); }));
        CHECK(!throws([] { (void) bowgun_state(4, {bowgun_attachment::silencer, bowgun_attachment::zoom_scope}); }));
        CHECK(rejects(bone_shooter, bowgun_state(), bowgun_state(0, {bowgun_attachment::silencer})));
        CHECK(rejects(bone_shooter, bowgun_state(), bowgun_state(0, {bowgun_attachment::long_barrel})));
        CHECK(rejects(shooters_barrel, bowgun_state(), bowgun_state(0, {bowgun_attachment::shield})));
        CHECK(rejects(shooters_barrel, bowgun_state(), bowgun_state(0, {bowgun_attachment::power_barrel})));
        CHECK(rejects(shooters_barrel, bowgun_state(2, {}), bowgun_state(1, {})));
        CHECK(rejects(data_structures::weapon(6, "Hunter's Bow II", true, 1000, 0, weapon_class::bow), bowgun_state(), bowgun_state(1, {})));
        CHECK(rejects(data_structures::weapon(7, "Iron Katana", false, 1000, 0, weapon_class::long_sword), bowgun_state(), bowgun_state(1, {})));
        try {
            (void) bowgun_refit::cost(bone_shooter, bowgun_state(), bowgun_state(0, {bowgun_attachment::silencer}));
            CHECK(false);
        }
        catch (const std::invalid_argument& error) {
            CHECK(std::string(error.what()).find("Bone Shooter") != std::string::npos);
        }
    }

    void test_weapon_cost_from_felyne() {
        const data_structures::weapon_cost cost = small_weapon_tree().cost({28, 29, 13}, 0, data_structures::step_kind::felyne);
        CHECK(cost.get_total_price() == 1000 + 850 + 1750);
        CHECK(cost.get_steps().at(0).get_kind() == data_structures::step_kind::felyne && cost.get_steps().at(0).get_materials().empty());
        CHECK(rejection({48, 479, 13}, 0, data_structures::step_kind::felyne) == "Bone is not sold by the Felyne");
    }
#ifdef __GLIBC__
    // kB of its own, not of the libraries
    long own_memory() {
        std::ifstream file("/proc/self/smaps_rollup");
        for (std::string word; file >> word;) {
            if (word == "Anonymous:") {
                long out = 0;
                file >> out;
                return out;
            }
        }
        return 0;
    }

    // what ended threads have freed stays with the program otherwise
    void test_freed_memory_goes_back_to_the_system() {
        constexpr int threads = 4;
        constexpr int blocks = 40000;
        static constexpr std::size_t block = 1000;
        std::vector<std::vector<std::unique_ptr<std::string>>> kept(threads);
        {
            std::vector<std::jthread> workers;
            for (std::vector<std::unique_ptr<std::string>>& mine : kept) {
                workers.emplace_back([&mine] {
                    for (int number = 0; number < blocks; number++) {
                        mine.push_back(std::make_unique<std::string>(block, 'x'));
                    }
                });
            }
        }
        // one that stays at the end of each holds all before it
        for (std::vector<std::unique_ptr<std::string>>& mine : kept) {
            mine.erase(mine.begin(), mine.end() - 1);
        }
        const long before = own_memory();
        common::return_free_memory();
        CHECK(before - own_memory() > 100000);
    }
#endif

    void test_schema_is_built_in() {
        // no db folder in the working directory, the schema has to come from the program itself
        const std::filesystem::path before = std::filesystem::current_path();
        std::filesystem::current_path(fresh_directory("built-in-schema"));
        const std::vector<std::string> statements = output::create_statements();
        std::filesystem::current_path(before);
        CHECK(!statements.empty());
        CHECK(std::ranges::find(statements, "PRAGMA user_version = " + std::to_string(common::SCHEMA_VERSION)) != statements.end());
        const auto first_table = std::ranges::find_if(statements, [](const std::string& statement) { return statement.find("TABLE") != std::string::npos; });
        CHECK(first_table != statements.end() && first_table->starts_with("CREATE TABLE"));
    }

    void test_line_stream_splits_lines() {
        std::vector<std::string> lines;
        {
            importer::line_stream stream([&](const std::string& line) { lines.push_back(line); });
            stream << "reading a.iso\n" << "  CREATE TABLE X\n" << "\r  rows: 25 of 100 statements" << std::flush << "\r  rows: 100 of 100 statements" << "\n" << "tail";
            stream.flush();
        }
        const std::vector<std::string> expected = {"reading a.iso", "  CREATE TABLE X", "  rows: 25 of 100 statements", "  rows: 100 of 100 statements", "tail"};
        CHECK(lines == expected);
    }

    void test_import_tells_the_tenths_of_the_fights() {
        std::ostringstream log;
        const auto tell = importer::tell_fights(log);
        for (int done = 1; done <= 25; done++) {
            tell(done, 25);
        }
        std::string expected;
        for (const int done : {3, 5, 8, 10, 13, 15, 18, 20, 23, 25}) {
            expected += "watching the monsters fight, " + std::to_string(done) + " of 25\n";
        }
        CHECK(log.str() == expected);
    }

    void test_failed_import_keeps_old_file() {
        const std::filesystem::path directory = fresh_directory("failed-import");
        const std::filesystem::path old_file = directory / "old.sqlite3";
        std::ofstream(old_file) << "old";
        std::ostringstream log;
        CHECK(throws([&] { importer::import_game(directory / "missing.iso", old_file, log); }));
        std::ifstream reread(old_file);
        const std::string content((std::istreambuf_iterator<char>(reread)), std::istreambuf_iterator<char>());
        CHECK(content == "old");
        CHECK(!std::filesystem::exists(directory / "old.sqlite3.new"));
    }
}

int main() {
    RUN(run_one_reports_an_exception_and_goes_on);
    RUN(run_counts_a_thrown_test_as_one_failure);
    RUN(run_one_restores_the_working_directory);
    RUN(test_slot_rules);
    RUN(test_threshold_rules);
    RUN(test_combination_key);
    RUN(test_combination_key_tells_plate_from_slot);
    RUN(test_combination_key_tells_far_index);
    RUN(test_combination_key_needs_equal_lengths);
    RUN(test_strictest_threshold_per_skill);
    RUN(test_flat_condition_is_one_branch);
    RUN(test_branches_of_groups);
    RUN(test_invalid_trees_throw);
    RUN(test_is_met_and_fits);
    RUN(test_tree_accepts_through_an_active_branch);
    RUN(test_tree_counts_a_penalty_of_a_group_skill);
    RUN(test_armor_set_slots_and_torso_inc);
    RUN(test_calculate_skill_points_is_idempotent);
    RUN(test_finalize_reports_each_threshold_once);
    RUN(test_finalize_reports_the_strictest_threshold);
    RUN(test_armor_set_total_order);
    RUN(test_total_order_uses_the_final_defence);
    RUN(test_defence_counts_the_defense_skill);
    RUN(test_resistance_counts_the_resistance_skills);
    RUN(test_all_resist_adds_up_with_each_element_skill);
    RUN(test_unreadable_resistance_threshold_throws);
    RUN(test_stat_altering_skills_needs_the_resistance_skills);
    RUN(test_negative_thresholds_are_counted);
    RUN(test_stat_altering_skills_reads_the_defence_bonus);
    RUN(test_defence_effect_reads_where_the_thresholds_sit);
    RUN(test_to_string_lists_are_alphabetical);
    RUN(test_to_lower_ascii);
    RUN(test_trailing_signed_number);
    RUN(test_work_units_cover_every_pair_once);
    RUN(test_solution_store_keeps_the_best_and_raises_the_cut);
    RUN(test_argument_defaults);
    RUN(test_argument_values);
    RUN(test_threshold_list_splitting);
    RUN(test_argument_errors);
    RUN(test_number_with_space_or_plus_is_refused);
    RUN(test_exclusion_arguments);
    RUN(test_database_option);
    RUN(test_help_asks_for_no_search);
    RUN(test_database_location);
    RUN(test_sqlite_round_trip);
    RUN(test_sqlite_error_keeps_code);
    RUN(test_foreign_keys_are_enforced);
    RUN(test_sql_script_runs_in_sqlite);
    RUN(test_game_data_cannot_change);
    RUN(test_path_text_is_utf8);
    RUN(test_split_option);
    RUN(test_strictest_threshold_ignores_input_order);
    RUN(test_failed_rename_leaves_no_file);
    RUN(test_half_written_database_is_taken_back);
    RUN(test_import_over_a_half_written_database);
    RUN(test_stale_journal_is_removed);
    RUN(test_blob_literal);
    RUN(test_sql_literal_for_sqlite);
    RUN(test_fold_case);
    RUN(test_is_valid_utf8);
    RUN(test_append_utf8_widths);
    RUN(test_to_utf8_keeps_only_valid_text);
    RUN(test_search_request_names_its_limits);
    RUN(test_armor_candidate_rules);
    RUN(test_fits_sex);
    RUN(test_rarity_bounds_exclude_pieces);
    RUN(test_exclusions_by_name);
    RUN(test_material_exclusion_needs_every_recipe);
    RUN(test_piece_without_recipe_stays);
    RUN(test_unknown_exclusion_names);
    RUN(test_decoration_candidate_rules);
    RUN(test_best_negative_points_per_slot);
    RUN(test_armor_candidates_order);
    RUN(test_game_data_names);
    RUN(test_conflicting_threshold_names);
    RUN(test_search_rejects_both_signs);
    RUN(test_search_rejects_two_skills_of_one_sign);
    RUN(test_group_by_profile);
    RUN(test_piece_group_rejects_empty);
    RUN(test_finalize_activates_six_skills);
    RUN(test_finalize_counts_an_empty_slot);
    RUN(test_inactive_defense_gives_no_defence);
    RUN(test_search_with_a_type_fully_excluded);
    RUN(test_search_rejects_an_inactive_desired_skill);
    RUN(test_desired_negative_threshold_is_not_a_penalty);
    RUN(test_search_keeps_a_set_with_an_inactive_penalty);
    RUN(test_search_keeps_a_reached_negative_threshold);
    RUN(test_search_reaches_a_negative_threshold_with_a_decoration);
    RUN(test_tree_search_keeps_a_redundant_decoration);
    RUN(test_flat_search_keeps_a_redundant_decoration);
    RUN(test_tree_decorates_past_a_branch_without_a_slot);
    RUN(test_tree_decorates_past_a_branch_with_a_penalty);
    RUN(test_tree_sets_hold_every_branch_set);
    RUN(test_defence_ranking);
    RUN(test_bounds_count_torso_inc_on_plate);
    RUN(test_bounds_cut_an_unreachable_negative_threshold);
    RUN(test_one_decoration_serves_two_thresholds);
    RUN(test_negative_thresholds_share_the_slots);
    RUN(test_negative_threshold_divides_by_the_rate);
    RUN(test_bounds_never_cut_a_solution);
    RUN(test_completion_front_matches_every_completion);
    RUN(test_completion_front_without_candidates);
    RUN(test_search_matches_exhaustive);
    RUN(test_tree_search_matches_branch_searches);
    RUN(test_console_listener_prints_the_old_lines);
    RUN(test_console_listener_flushes_every_found_set);
    RUN(test_many_branches_are_told);
    RUN(test_listener_hears_every_unit_and_set);
    RUN(test_stopped_search_is_not_complete);
    RUN(test_failed_worker_stops_the_others);
    RUN(test_stop_ends_a_large_group);
    RUN(test_stop_ends_the_sets_of_one_member);
    RUN(test_set_texts_are_the_old_text);
    RUN(test_stop_after_the_last_unit_keeps_the_result_complete);
    RUN(test_upgrade_steps_of_leather_helm);
    RUN(test_upgrade_steps_of_monoblos_mail);
    RUN(test_upgrade_steps_without_extension);
    RUN(test_upgrade_steps_reject_falling_thresholds);
    RUN(test_upgrade_steps_reject_impossible_price);
    RUN(test_upgrade_steps_keep_prices_above_two_to_the_31);
    RUN(test_model_rejects_merged_records_with_other_upgrades);
    RUN(test_model_checks_the_sex_of_the_listed_record);
    RUN(test_model_rejects_recipe_of_unknown_piece);
    RUN(test_model_rejects_merged_weapon_recipes);
    RUN(test_recipe_marks_are_read);
    RUN(test_broken_recipe_marks_stop_the_import);
    RUN(test_model_rejects_merged_pieces_of_two_rules);
    RUN(test_model_writes_armor_upgrades);
    RUN(model_has_game_indexes);
    RUN(test_model_rejects_upgrade_with_unknown_item);
    RUN(model_writes_decoration_prices);
    RUN(descriptions_lose_the_lines_and_colours_of_the_game);
    RUN(model_writes_descriptions_and_combinations);
    RUN(test_felyne_lists_read_until_the_end_mark);
    RUN(test_felyne_lists_reject_pointer_outside_module);
    RUN(test_weapon_draws_read_until_the_zero_item);
    RUN(test_weapon_draws_reject_a_broken_table);
    RUN(test_model_writes_weapon_draws);
    RUN(test_model_rejects_draws_that_do_not_fit);
    RUN(test_drawn_weapon_costs_the_stone_and_a_flat_price);
    RUN(test_is_overlay_checks_magic_address_and_name);
    RUN(test_model_writes_felyne_offers);
    RUN(test_model_writes_weapon_class);
    RUN(test_model_rejects_wrong_weapon_class);
    RUN(test_model_rejects_upgrade_with_bowgun);
    RUN(test_tmh_reads_index8_swizzled);
    RUN(test_tmh_reads_index4);
    RUN(test_tmh_rejects_other_files);
    RUN(test_icons_cut_from_sprites);
    RUN(test_decoration_colour_from_item_record);
    RUN(item_look_reads_icon_and_colour);
    RUN(decoration_price_from_item_record);
    RUN(item_icons_cut_from_sprites);
    RUN(status_icons_cut_from_sprites);
    RUN(note_icon_cut_from_its_sprite);
    RUN(attack_factor_has_to_be_a_factor);
    RUN(two_attributes_stop_at_the_end_mark);
    RUN(blade_properties_reject_what_the_game_lacks);
    RUN(ranged_properties_reject_what_the_game_lacks);
    RUN(save_cipher_from_code);
    RUN(save_cipher_rejects_odd_code);
    RUN(test_quests_in_reads_records);
    RUN(test_quests_in_rejects_broken_record);
    RUN(test_model_writes_quests);
    RUN(test_model_writes_what_quests_give);
    RUN(test_model_writes_what_creatures_give);
    RUN(test_model_writes_the_ways_of_monsters);
    RUN(test_model_writes_what_zones_give);
    RUN(test_model_rejects_quest_with_two_names);
    RUN(test_model_rejects_missing_felyne_quest);
    RUN(test_model_rejects_felyne_piece_of_wrong_sex);
    RUN(test_schema_version_is_required);
    RUN(test_failed_import_leaves_no_file);
    RUN(test_import_replaces_existing_file);
    RUN(test_weapon_chains_follow_every_parent);
    RUN(weapon_starts_follow_the_data);
    RUN(decoration_costs_by_variant);
    RUN(test_weapon_cost_from_forge);
    RUN(test_weapon_cost_from_owned);
    RUN(test_weapon_cost_forging_midway);
    RUN(test_weapon_cost_owned_target);
    RUN(test_weapon_cost_counts_bought_steps);
    RUN(test_weapon_cost_with_ticket);
    RUN(test_weapon_cost_rejects_impossible_start);
    RUN(test_weapon_upgrade_step_same_from_every_parent);
    RUN(test_weapon_find_ignores_case);
    RUN(test_weapon_chains_skip_a_cycle);
    RUN(test_weapon_argument);
    RUN(test_weapon_conflicts_with_style_and_slots);
    RUN(test_empty_weapon_name);
    RUN(test_weapon_takes_one_name);
    RUN(test_options_with_weapon);
    RUN(test_armor_ways_list_every_recipe);
    RUN(test_armor_cost_of_each_way);
    RUN(test_armor_cost_rejects_impossible_way);
    RUN(test_armor_upgrade_from_level);
    RUN(test_armor_set_cost_skips_owned);
    RUN(test_weapon_cost_from_felyne);
    RUN(test_bowgun_refit_level_ups);
    RUN(test_bowgun_refit_attachments);
    RUN(test_bowgun_refit_opposite_attachment_removes_for_free);
    RUN(test_bowgun_refit_removals);
    RUN(test_bowgun_refit_same_state_is_free);
    RUN(test_bowgun_refit_rejects_invalid_states);
    RUN(test_weapon_tree_rejects_class_of_other_kind);
    RUN(test_felyne_quest_from_id);
    RUN(test_load_felyne_quest);
    RUN(test_schema_is_built_in);
#ifdef __GLIBC__
    RUN(test_freed_memory_goes_back_to_the_system);
#endif
    RUN(test_line_stream_splits_lines);
    RUN(test_import_tells_the_tenths_of_the_fights);
    RUN(test_failed_import_keeps_old_file);

    std::filesystem::remove_all(run_directory);
    std::cout << checks - failures << "/" << checks << " checks passed\n";
    if (failures > 0) {
        std::cerr << failures << " check(s) failed\n";
        return 1;
    }
    return 0;
}
