//
// The parts of the window program that need no window: the saved searches, the names and the state of the game data.
// The checks against the real game data run only when SETSMITH_DB names the file.
//

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <expected>
#include <filesystem>
#include <format>
#include <fstream>
#include <functional>
#include <iostream>
#include <iterator>
#include <new>
#include <sqlite3.h>
#include <sstream>
#include <stdexcept>
#include <map>
#include <memory>
#include <optional>
#include <random>
#include <set>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include "common/sqlite_database.h"
#include "import/importer.h"
#include "common/sqlite_error.h"
#include "notices/problem_of.h"
#include "save_game/save_error.h"
#include "user_data/newer_file_error.h"
#include "iso/iso_error.h"
#include "fights/fight_pace.h"
#include "fights/fight_queue.h"
#include "support/later_fights.h"
#include "support/made_up_game.h"
#include "support/made_up_iso.h"
#include "common/sqlite_statement.h"
#include "common/string_tools.h"
#include "data_structures/exclusions.h"
#include "common/database_location.h"
#include "data_structures/armor_piece.h"
#include "data_structures/armor_piece_record.h"
#include "data_structures/armor_set.h"
#include "data_structures/decoration.h"
#include "data_structures/game_data.h"
#include "data_structures/recipe_book.h"
#include "data_structures/skill_names.h"
#include "data_structures/skill_threshold.h"
#include "data_structures/skill_with_thresholds.h"
#include "data_structures/weapon_tree.h"
#include "db/controller.h"
#include "game_data_status/inspect.h"
#include "common/felyne_quests.h"
#include "common/schema_version.h"
#include "sql/statements.h"
#include "search_logic/console_listener.h"
#include "search_logic/exclusion_filter.h"
#include "search_logic/search.h"
#include "search_session/combination_book.h"
#include "search_session/decoration_placement.h"
#include "search_session/weapon_choice.h"
#include "search_session/weapon_damage.h"
#include "damage/monster_list.h"
#include "search_session/weapon_ways.h"
#include "search_session/weapon_in_set.h"
#include "search_session/weapon_words.h"
#include "user_data/weapon_paths.h"
#include "search_session/weapon_tree_layout.h"
#include "search_session/set_costing.h"
#include "data_structures/armor_costs.h"
#include "data_structures/decoration_costs.h"
#include "search_session/extra_progress.h"
#include "search_session/find_extra.h"
#include "search_session/form_choices.h"
#include "search_session/live_results.h"
#include "search_session/ammo_clips.h"
#include "search_session/loaded_game.h"
#include "search_session/key_items.h"
#include "search_session/obtained_items.h"
#include "search_session/out_of_reach.h"
#include "search_session/run_search.h"
#include "search_session/search_session.h"
#include "search_session/set_overview.h"
#include "search_session/skill_groups.h"
#include "user_data/threshold_choice.h"
#include "user_data/condition_edit.h"
#include "user_data/condition_group.h"
#include "user_data/condition_tree.h"
#include "user_data/conversion.h"
#include "user_data/goal_conversion.h"
#include "user_data/goal_set.h"
#include "search_session/goal_progress.h"
#include "user_data/newer_file_error.h"
#include "user_data/chosen_monster.h"
#include "user_data/current_search.h"
#include "user_data/goal_records.h"
#include "user_data/owned_records.h"
#include "user_data/saved_searches.h"
#include "user_data/user_file.h"
#include "reference/reference_catalog.h"
#include "reference/reference_history.h"
#include "reference/weak_elements.h"
#include "damage/body_part.h"
#include "save_game/aes128.h"
#include "save_game/sha1.h"
#include "save_game/save_error.h"
#include "save_game/save_unlock.h"
#include "save_game/unlocked_save.h"
#include "save_game/hunter_block.h"
#include "save_game/owned_from_save.h"
#include "user_data/owned_list.h"
#include "support/made_up_save.h"
#include "support/test_choice.h"
#include "user_data/save_source.h"
#include "game/save_keys.h"
#include "iso/iso_image.h"

namespace {
    int failures = 0;
    int checks = 0;

    void check(const bool condition, const std::string& what, const int line) {
        checks++;
        if (!condition) {
            failures++;
            std::cerr << "FAIL (line " << line << "): " << what << "\n";
        }
    }

#define CHECK(expression) check((expression), #expression, __LINE__)

    std::string kind_text(const data_structures::step_kind kind) {
        switch (kind) {
            case data_structures::step_kind::owned: return "owned";
            case data_structures::step_kind::forge: return "forge";
            case data_structures::step_kind::ticket: return "ticket";
            case data_structures::step_kind::upgrade: return "upgrade";
            case data_structures::step_kind::felyne: return "Felyne";
            case data_structures::step_kind::draw: return "draw";
        }
        return "?";
    }

    // "from Bone Blade, forge, 8 steps", the steps are the upgrades after the start
    std::string path_label(const data_structures::weapon_tree& tree, const user_data::weapon_path& path) {
        const std::size_t steps = path.get_chain().size() - 1 - path.get_start_index();
        return std::format("from {}, {}, {} step{}", user_data::weapon_by_id(tree, path.get_chain().at(path.get_start_index())).get_name(), kind_text(path.get_start()), steps,
                           steps == 1 ? "" : "s");
    }

    // a path as path_label, a piece "forge 0" with the recipe from 0, a decoration the recipe alone
    std::string way_label(const data_structures::weapon_tree& tree, const user_data::cost_way& way) {
        if (const auto* piece = std::get_if<data_structures::piece_choice>(&way)) {
            return std::format("{} {}", kind_text(piece->get_kind()), piece->get_variant());
        }
        const auto* path = std::get_if<user_data::weapon_path>(&way);
        return path != nullptr ? path_label(tree, *path) : std::to_string(std::get<int>(way));
    }

    // false when the test threw, the exception written to errors
    bool run_one(const std::string& name, const std::function<void()>& test, std::ostream& errors) {
        try {
            test();
            return true;
        }
        catch (const std::exception& error) {
            errors << "FAIL (" << name << "): unexpected exception: " << error.what() << "\n";
        }
        catch (...) {
            errors << "FAIL (" << name << "): unexpected exception\n";
        }
        return false;
    }

    using test_support::test_choice;

    // the tests this process runs: one of several parts, or the named ones
    test_choice chosen;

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
#define RUN_CHOSEN(test, ...) if (chosen.takes(#test)) RUN(test, __VA_ARGS__)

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

    void test_choice_deals_every_test_once() {
        std::map<std::string, int> taken;
        for (const std::string part : {"1/3", "2/3", "3/3"}) {
            test_choice choice = test_choice::from({"--part", part}).value();
            for (const std::string name : {"a", "b", "c", "d"}) {
                taken[name] += choice.takes(name);
            }
            CHECK(choice.is_complete());
        }
        CHECK((taken == std::map<std::string, int>{{"a", 1}, {"b", 1}, {"c", 1}, {"d", 1}}));
        for (const std::string wrong : {"0/3", "4/3", "2", "2/3x", "a/b", ""}) {
            CHECK(!test_choice::from({"--part", wrong}));
        }
        CHECK(!test_choice::from({"--part"}));
        test_choice named = test_choice::from({"b", "typo"}).value();
        CHECK(!named.takes("a") && named.takes("b") && !named.is_complete());
        test_choice all;
        CHECK(all.takes("a") && all.takes("b"));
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

    bool throws(const std::function<void()>& action) {
        try {
            action();
        }
        catch (const std::exception&) {
            return true;
        }
        return false;
    }

    // one directory per run, so that two runs at the same time do not share files
    const std::filesystem::path run_directory = std::filesystem::temp_directory_path() / ("mhfu-app-tests-" + std::to_string(std::random_device()()));

    constexpr char user_schema_sql[] = {
#embed "../user_schema.sql"
    };
    constexpr char user_schema_2_sql[] = {
#embed "../user_schema_2.sql"
    };
    constexpr char user_schema_3_sql[] = {
#embed "../user_schema_3.sql"
    };
    constexpr char user_schema_4_sql[] = {
#embed "../user_schema_4.sql"
    };
    constexpr char user_schema_5_sql[] = {
#embed "../user_schema_5.sql"
    };
    constexpr char user_schema_6_sql[] = {
#embed "../user_schema_6.sql"
    };
    constexpr char user_schema_7_sql[] = {
#embed "../user_schema_7.sql"
    };
    constexpr char user_schema_8_sql[] = {
#embed "../user_schema_8.sql"
    };
    constexpr char user_schema_9_sql[] = {
#embed "../user_schema_9.sql"
    };
    constexpr char user_schema_10_sql[] = {
#embed "../user_schema_10.sql"
    };
    constexpr char user_schema_11_sql[] = {
#embed "../user_schema_11.sql"
    };
    constexpr char user_schema_12_sql[] = {
#embed "../user_schema_12.sql"
    };
    constexpr char user_schema_13_sql[] = {
#embed "../user_schema_13.sql"
    };

    // gives an empty user file the structure of an older version
    void write_version(common::sqlite_database& database, const int version) {
        const std::array<std::string, 13> steps = {
            std::string(user_schema_sql, sizeof user_schema_sql),
            std::string(user_schema_2_sql, sizeof user_schema_2_sql),
            std::string(user_schema_3_sql, sizeof user_schema_3_sql),
            std::string(user_schema_4_sql, sizeof user_schema_4_sql),
            std::string(user_schema_5_sql, sizeof user_schema_5_sql),
            std::string(user_schema_6_sql, sizeof user_schema_6_sql),
            std::string(user_schema_7_sql, sizeof user_schema_7_sql),
            std::string(user_schema_8_sql, sizeof user_schema_8_sql),
            std::string(user_schema_9_sql, sizeof user_schema_9_sql),
            std::string(user_schema_10_sql, sizeof user_schema_10_sql),
            std::string(user_schema_11_sql, sizeof user_schema_11_sql),
            std::string(user_schema_12_sql, sizeof user_schema_12_sql),
            std::string(user_schema_13_sql, sizeof user_schema_13_sql),
        };
        for (int step = 0; step < version; step++) {
            database.execute(steps.at(step));
        }
    }

    std::filesystem::path fresh_directory(const std::string& name) {
        const std::filesystem::path directory = run_directory / name;
        std::filesystem::remove_all(directory);
        std::filesystem::create_directories(directory);
        return directory;
    }

    std::string bytes_of(const std::filesystem::path& file) {
        std::ifstream stream(file, std::ios::binary);
        return {std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
    }

    int count_rows(const std::filesystem::path& file, const std::string& sql, const int id) {
        const common::sqlite_database database = common::sqlite_database::open_read_only(file);
        common::sqlite_statement query = database.prepare(sql);
        query.bind(1, id);
        return query.step() ? query.column_int(0) : -1;
    }

    // 18 icons in two sizes, each whole and with both see-through and solid pixels; the pixels themselves stay out of the tests
    // what versions 5 and 6 added: game numbers of the pieces, item icons and colours, what unlocks a save, decoration prices
    void game_data_has_every_table(const std::filesystem::path& file) {
        const common::sqlite_database database = common::sqlite_database::open_read_only(file);
        const auto number = [&](const std::string& sql) {
            common::sqlite_statement query = database.prepare(sql);
            return query.step() ? query.column_int(0) : -1;
        };
        CHECK(number("SELECT COUNT(*) FROM ARMOR_GAME_INDEXES") == 2091);
        CHECK(number("SELECT COUNT(DISTINCT ARMOR_PIECE_ID) FROM ARMOR_GAME_INDEXES") == 2075);
        CHECK(number("SELECT COUNT(*) FROM ITEM WHERE (SELECT COUNT(*) FROM ICONS WHERE NAME = 'item_' || ITEM.ICON) != 2") == 0);
        CHECK(number("SELECT COUNT(*) FROM ICONS") == 36 + 3 + 1 + 2 * number("SELECT COUNT(DISTINCT ICON) FROM ITEM") + number("SELECT COUNT(DISTINCT ICON) FROM CREATURE"));
        CHECK(number("SELECT COUNT(*) FROM SAVE_KEYS WHERE length(PSP_KEY) = 16 AND length(SALT) = 20") == 2);
        CHECK(number("SELECT COUNT(*) FROM SAVE_KEYS") == 2);
        CHECK(number("SELECT COUNT(*) FROM SAVE_CIPHER WHERE length(DECODE_TABLE) = 256") == 1);
        CHECK(number("SELECT COUNT(*) FROM SAVE_CIPHER") == 1);
        CHECK(number("SELECT COUNT(*) FROM (SELECT ITEM_ID FROM ARMOR_PIECE_MATERIALS UNION SELECT ITEM_ID FROM DECORATION_MATERIALS"
                     " UNION SELECT ITEM_ID FROM WEAPON_MATERIALS UNION SELECT ITEM_ID FROM ARMOR_UPGRADES)") == 743);
        // the price of the item record follows the slot size
        CHECK(number("SELECT COUNT(DISTINCT SLOT_SIZE) FROM DECORATIONS") == number("SELECT COUNT(DISTINCT SLOT_SIZE || '-' || PRICE) FROM DECORATIONS"));
        CHECK(number("SELECT COUNT(*) FROM DECORATIONS WHERE PRICE > 0") == 168);
    }

    void game_data_has_icons(const std::filesystem::path& file) {
        const common::sqlite_database database = common::sqlite_database::open_read_only(file);
        common::sqlite_statement query = database.prepare("SELECT NAME, SIZE, WIDTH, HEIGHT, length(PIXELS), hex(PIXELS) FROM ICONS");
        const std::set<std::string> marks = {"poison", "sleep", "paralysis", "note"};
        std::set<std::pair<std::string, int>> found;
        while (query.step()) {
            const int size = query.column_int(1);
            found.insert({query.column_text(0), size});
            // the marks of the quest screen are narrower
            const int width = marks.contains(query.column_text(0)) ? 12 : size;
            CHECK(query.column_int(2) == width && query.column_int(3) == size);
            CHECK(query.column_int(4) == width * size * 4);
            const std::string pixels = query.column_text(5);
            bool clear = false;
            bool solid = false;
            for (std::size_t alpha = 6; alpha + 2 <= pixels.size(); alpha += 8) {
                clear = clear || pixels.substr(alpha, 2) == "00";
                solid = solid || pixels.substr(alpha, 2) == "FF";
            }
            CHECK(clear && solid);
        }
        std::vector<std::string> names = {"helmet", "plate", "gauntlets", "waist", "leggings", "no_weapon", "decoration"};
        for (int kind = 0; kind <= 10; kind++) {
            names.push_back("weapon_" + std::to_string(kind));
        }
        CHECK(std::ranges::count_if(found, [](const auto& icon) { return !icon.first.starts_with("item_") && !icon.first.starts_with("monster_"); }) == 36 + 3 + 1);
        for (const std::string& name : names) {
            CHECK(found.contains({name, 24}) && found.contains({name, 16}));
        }
        CHECK(std::ranges::all_of(marks, [&](const std::string& name) { return found.contains({name, 16}); }));
    }

    // the counts of decorations per colour, read from the game with a separate script on 2026-11-15
    void decorations_have_game_colours(const std::filesystem::path& file) {
        const common::sqlite_database database = common::sqlite_database::open_read_only(file);
        common::sqlite_statement query = database.prepare("SELECT COLOR, COUNT(*) FROM DECORATIONS GROUP BY COLOR");
        std::map<int, int> counts;
        while (query.step()) {
            counts.emplace(query.column_int(0), query.column_int(1));
        }
        const std::map<int, int> expected = {{0xFFFFFF, 20}, {0xFF5D5D, 17}, {0x73CB8D, 15}, {0x96B5FD, 18}, {0xFFD35D, 16},
                                             {0xB895C6, 17}, {0x9BDFF0, 17}, {0xFF985D, 15}, {0xED93A4, 14}, {0xA0A0A0, 19}};
        CHECK(counts == expected);
    }

    // the values of the game for weapons seen on its screens, and rules that hold for every weapon
    void weapon_properties_from_the_game(const std::filesystem::path& file) {
        const common::sqlite_database database = common::sqlite_database::open_read_only(file);
        // the columns of the rows, " | " between rows
        const auto rows = [&](const std::string& columns, const std::string& table, const std::string& weapon, const std::string& order) {
            common::sqlite_statement query =
                database.prepare("SELECT " + columns + " FROM " + table + " WHERE " + (table == "WEAPON" ? "ID" : "WEAPON_ID") + " = (SELECT ID FROM WEAPON WHERE NAME = ?) ORDER BY " + order);
            query.bind(1, weapon);
            std::string out;
            while (query.step()) {
                out += (out.empty() ? "" : " | ") + query.column_text(0);
            }
            return out;
        };
        const auto attributes = [&](const std::string& weapon) { return rows("KIND || ' ' || VALUE", "WEAPON_ATTRIBUTES", weapon, "POSITION"); };
        const auto shots = [&](const std::string& weapon) { return rows("LEVEL || ' ' || KIND || ' ' || EXTRA", "WEAPON_SHOTS", weapon, "LEVEL"); };
        const auto plain = [&](const std::string& weapon) { return rows("DEFENCE || ' ' || AFFINITY || ' ' || ATTACK_FACTOR", "WEAPON", weapon, "ID"); };
        CHECK(plain("Valkyrie Blade") == "6 0 480");
        CHECK(plain("Akantor Broadswrd S") == "0 40 480");
        CHECK(plain("Ukanlos Slicer") == "10 -30 480");
        CHECK(plain("Blango Destructor") == "0 10 480");
        CHECK(plain("Bone Shooter") == "0 0 120");
        CHECK(rows("LEVEL || ' ' || RED || ' ' || ORANGE || ' ' || YELLOW || ' ' || GREEN || ' ' || BLUE || ' ' || WHITE || ' ' || PURPLE", "WEAPON_SHARPNESS", "Valkyrie Blade", "WEAPON_ID") ==
              "2 80 110 220 320 380 430 450");
        CHECK(attributes("Valkyrie Blade").empty());
        CHECK(attributes("Ukanlos Slicer") == "ice 12");
        CHECK(attributes("Sea God Leviathan") == "water 37");
        CHECK(attributes("Blango Destructor") == "ice 35");
        CHECK(attributes("Fanatic Dragonwd LS") == "paralysis 24");
        CHECK(attributes("Volcanic Rock") == "fire 32");
        CHECK(attributes("Melting Wail+") == "fire 18 | poison 18");
        CHECK(attributes("Blango Fur Bow I") == "ice 6");
        CHECK(shots("Hunter's Bow I") == "1 0 0 | 2 0 0 | 3 1 0 | 4 6 1");
        CHECK(shots("Eraser") == "1 12 0 | 2 3 0 | 3 13 0 | 4 14 0");
        // a bow of two levels gets only a third one
        CHECK(shots("Akantor Chaos Bow") == "1 8 0 | 2 13 0 | 3 4 1");
        CHECK(rows("RELOAD || ' ' || RECOIL", "WEAPON_BOWGUNS", "Bone Shooter", "WEAPON_ID") == "4 2");
        CHECK(rows("STAGE_1 || ' ' || STAGE_2 || ' ' || STAGE_3 || ' ' || STAGE_4 || ' ' || STAGE_5", "WEAPON_BOWGUNS", "Raven Heirloom", "WEAPON_ID") == "0 20 30 40 50");

        const auto number = [&](const std::string& query_text) {
            common::sqlite_statement query = database.prepare(query_text);
            return query.step() ? query.column_int(0) : -1;
        };
        CHECK(number("SELECT COUNT(*) FROM WEAPON_SHARPNESS") == 1149);
        CHECK(number("SELECT COUNT(*) FROM WEAPON WHERE RANGED = 0") == 1149);
        CHECK(number("SELECT COUNT(*) FROM WEAPON_BOWGUNS") == 236);
        CHECK(number("SELECT COUNT(*) FROM WEAPON_SHOTS WHERE LEVEL = 1") == 117);
        CHECK(number("SELECT COUNT(*) FROM WEAPON_ATTRIBUTES WHERE POSITION = 1") == 15);
        CHECK(number("SELECT COUNT(*) FROM WEAPON_SHARPNESS WHERE RED > ORANGE OR ORANGE > YELLOW OR YELLOW > GREEN OR GREEN > BLUE OR BLUE > WHITE OR WHITE > PURPLE") == 0);
        CHECK(number("SELECT COUNT(*) FROM WEAPON_ATTRIBUTES WHERE VALUE <= 0") == 0);
        // 53 weapons of level 6 show their whole bar, 45 of level 0 cannot lose any
        CHECK(number("SELECT COUNT(*) FROM WEAPON_SHARPNESS WHERE LEVEL = 6") == 53);
        CHECK(number("SELECT COUNT(*) FROM WEAPON_SHARPNESS WHERE LEVEL = 0") == 45);
    }

    int piece_id_of(const user_data::loaded_game& game, const std::string& name) {
        for (const data_structures::armor_piece_record& record : game.get_data().get_armor_pieces()) {
            if (record.get_piece()->get_name() == name) {
                return record.get_piece()->get_id();
            }
        }
        throw std::runtime_error("the game has no piece " + name);
    }

    void smithy_book_reads_both_ways(const std::filesystem::path& file) {
        using enum user_data::gear_kind;
        const user_data::loaded_game game = user_data::loaded_game::load(file);
        const user_data::smithy_book& smithy = game.get_smithy();
        // counted from the recipe tables of BOOT.BIN with a script of its own
        std::size_t used = 0;
        std::size_t links = 0;
        std::size_t most = 0;
        bool both_ways = true;
        for (const user_data::material_entry& material : game.get_materials()) {
            const int item = material.get_item_id();
            const std::vector<user_data::gear_ref>& gear = smithy.key_for(item);
            used += gear.empty() ? 0 : 1;
            links += gear.size();
            most = std::max(most, gear.size());
            both_ways = both_ways && std::ranges::is_sorted(gear, {}, &user_data::gear_ref::get_kind) && std::ranges::all_of(gear, [&](const user_data::gear_ref& one) {
                return std::ranges::any_of(smithy.recipes_of(one), [item](const user_data::smithy_recipe& recipe) { return std::ranges::contains(recipe.get_keys(), item); });
            });
        }
        CHECK(both_ways);
        CHECK(used == 470);
        CHECK(links == 2981);
        CHECK(most == 76 && smithy.key_for(911).size() == 76);

        const std::vector<user_data::smithy_recipe>& boots = smithy.recipes_of({piece, piece_id_of(game, "Chrome Metal Boots")});
        CHECK(boots.size() == 1 && boots.at(0).get_rule() == user_data::smithy_rule::keys && boots.at(0).get_keys() == std::vector<int>({910, 205}));
        CHECK(boots.at(0).get_materials().size() == 2 && boots.at(0).get_materials().at(1).get_item_name() == "Dragonite Ore");
        const std::vector<user_data::smithy_recipe>& hood = smithy.recipes_of({piece, piece_id_of(game, "Mafumofu Hood")});
        CHECK(hood.size() == 1 && hood.at(0).get_rule() == user_data::smithy_rule::always && hood.at(0).get_keys().empty());
        CHECK(smithy.recipes_of({piece, piece_id_of(game, "Comrade Piercing")}).size() == 2);
        const std::vector<user_data::smithy_recipe>& blade = smithy.recipes_of({weapon, game.get_weapons().find("Buster Blade G")->get_id()});
        CHECK(blade.size() == 1 && blade.at(0).get_rule() == user_data::smithy_rule::last_quest);
        CHECK(smithy.recipes_of({piece, -1}).empty() && smithy.key_for(-1).empty());
        CHECK(game.quest_name(common::LAST_QUEST) == "Absolute Zero" && !game.quest_name(-1).has_value());
    }

    void smithy_book_tells_the_ways(const std::filesystem::path& file) {
        using enum user_data::gear_kind;
        using data_structures::step_kind;
        const user_data::loaded_game game = user_data::loaded_game::load(file);
        const user_data::smithy_book& smithy = game.get_smithy();
        const auto weapon_id = [&game](const std::string& name) { return game.get_weapons().find(name)->get_id(); };
        const auto kinds = [&smithy](const user_data::gear_ref& gear) {
            std::vector<step_kind> out;
            std::ranges::transform(smithy.recipes_of(gear), std::back_inserter(out), &user_data::smithy_recipe::get_kind);
            return out;
        };
        CHECK(kinds({weapon, weapon_id("Agito")}) == (std::vector{step_kind::forge, step_kind::ticket}));
        CHECK(kinds({piece, piece_id_of(game, "Comrade Piercing")}) == (std::vector{step_kind::forge, step_kind::ticket}));
        CHECK(kinds({piece, piece_id_of(game, "Chrome Metal Boots")}) == std::vector{step_kind::ticket});

        const std::optional<user_data::weapon_upgrade_recipe>& agito = smithy.upgrade_to(weapon_id("Agito"));
        CHECK(agito.has_value() && agito->get_from() == std::vector<int>{weapon_id("Executioner")} && agito->get_materials().size() == 3);
        const std::optional<user_data::weapon_upgrade_recipe>& horn = smithy.upgrade_to(weapon_id("Bone Horn"));
        CHECK(horn.has_value() && horn->get_from().size() == 2);
        CHECK(!smithy.upgrade_to(weapon_id("Buster Blade G")).has_value() && !smithy.upgrade_to(-1).has_value());

        const user_data::material_uses ore = smithy.uses_of(205);
        CHECK(ore.get_weapons() == 79 && ore.get_pieces() == 110 && ore.get_decorations() == 2 && !ore.is_for_armor_upgrades());
        CHECK(smithy.uses_of(223).is_for_armor_upgrades() && smithy.uses_of(223).get_weapons() == 0);
        CHECK(smithy.uses_of(-1) == user_data::material_uses());
    }

    void item_combinations_read_both_ways(const std::filesystem::path& file) {
        const user_data::loaded_game game = user_data::loaded_game::load(file);
        const user_data::item_combinations& book = game.get_combinations();
        const std::vector<user_data::item_combination>& potion = book.making(7);
        CHECK(potion.size() == 1 && potion.at(0).get_result() == 7 && potion.at(0).get_chance() == 95 && potion.at(0).get_most() == 1 && !potion.at(0).is_alchemy());
        CHECK(potion.size() == 1 && potion.at(0).other_than(163) == potion.at(0).get_second() && potion.at(0).other_than(potion.at(0).get_second()) == 163);
        CHECK(book.using_item(7).size() == 2 && book.using_item(93).size() == 21);
        CHECK(book.making(-1).empty() && book.using_item(-1).empty());
        // the game takes an item with itself nowhere, so every combination is told twice
        std::size_t made = 0;
        std::size_t used = 0;
        for (int item = 1; item < 1262; item++) {
            made += book.making(item).size();
            used += book.using_item(item).size();
        }
        CHECK(made == 172 && used == 344);
    }

    void description_book_knows_everything(const std::filesystem::path& file) {
        using enum user_data::gear_kind;
        const user_data::loaded_game game = user_data::loaded_game::load(file);
        const user_data::description_book& book = game.get_descriptions();
        CHECK(book.of_item(7) == "Restores a small amount of Health.");
        CHECK(book.of({piece, piece_id_of(game, "Leather Belt")}) == "Made from light materials on a base of leather. A basic belt aimed at the masses.");
        CHECK(book.of({weapon, game.get_weapons().find("Chain Blitz")->get_id()}) == "Experimental technology for rapid fire functions. Rapid Fire of Normal S Lv1.");
        CHECK(std::ranges::all_of(game.get_weapons().get_weapons(), [&book](const data_structures::weapon& one) { return !book.of({weapon, one.get_id()}).empty(); }));
        CHECK(std::ranges::all_of(game.get_data().get_armor_pieces(), [&book](const data_structures::armor_piece_record& one) { return !book.of({piece, one.get_piece()->get_id()}).empty(); }));
        CHECK(std::ranges::all_of(game.get_data().get_decorations(), [&book](const data_structures::decoration& one) { return !book.of({decoration, one.get_id()}).empty(); }));
        CHECK(book.of_item(-1).empty() && book.of({weapon, -1}).empty());
    }

    void weapon_stats_have_shelling_and_coatings(const std::filesystem::path& file) {
        const user_data::loaded_game game = user_data::loaded_game::load(file);
        int gunlances = 0;
        for (const data_structures::weapon& one : game.get_weapons().get_weapons()) {
            // the game writes the level into the description of every Gunlance
            if (const std::optional<user_data::weapon_shells>& shells = game.weapon_stats_of(one.get_id()).get_shells()) {
                gunlances++;
                CHECK(game.get_descriptions().of({user_data::gear_kind::weapon, one.get_id()}).contains(std::format("Lv{}", shells->get_level())));
            }
        }
        CHECK(gunlances == 87);
        const user_data::loaded_game& same = game;
        std::map<user_data::coating_kind, int> bows;
        for (const data_structures::weapon& one : same.get_weapons().get_weapons()) {
            for (const user_data::coating_kind kind : same.weapon_stats_of(one.get_id()).get_coatings().get_kinds()) {
                bows[kind]++;
            }
        }
        using enum user_data::coating_kind;
        CHECK(bows == (std::map<user_data::coating_kind, int>{{power, 105}, {poison, 78}, {paralysis, 72}, {sleep, 72}, {close_range, 60}, {paint, 117}}));
    }

    void ammo_clips_by_name(const std::filesystem::path& file) {
        const user_data::loaded_game game = user_data::loaded_game::load(file);
        const user_data::weapon_stats& stats = game.weapon_stats_of(game.get_weapons().find("Rajang Barrage")->get_id());
        std::vector<std::string> told;
        for (const user_data::ammo_clips& one : user_data::ammo_clips_of(*stats.get_bowgun(), game.get_moves().get_shots())) {
            std::string line = one.get_name();
            for (const int clip : one.get_clips()) {
                line += std::format(" {}", clip);
            }
            told.push_back(line);
        }
        // what only a skill makes it load is not there
        CHECK(told == (std::vector<std::string>{"Normal S 9 9 12", "Pierce S 4 4 4", "Crag S 2 2 2", "Clust S 1 0 0", "Flaming S 3", "Water S 3", "Thunder S 3", "Para S 3 1"}));
    }

    void felyne_stage_is_the_lowest(const std::filesystem::path& file) {
        const user_data::loaded_game game = user_data::loaded_game::load(file);
        const auto stage = [&](const std::string& name, const bool female) { return game.felyne_stage_of(piece_id_of(game, name), female); };
        CHECK(stage("Leather Helm", false) == 0);
        CHECK(stage("Chain Helm", false) == 1);
        CHECK(stage("Silver Metal Boots", false) == 2);
        CHECK(stage("Chrome Metal Coat", false) == 3);
        CHECK(stage("Pink Metal Boots", true).has_value() && !stage("Pink Metal Boots", false).has_value());
        CHECK(!stage("Velociprey Helm S", false).has_value());
    }

    // the levels 0 to 14 of the save, one stage behind quests 10104, 10302 and 10501
    void felyne_stage_follows_the_level() {
        const std::vector<int> stages = {0, 0, 1, 1, 2, 2, 3, 3, 3, 3, 3, 3, 3, 3, 3};
        for (int level = 0; level <= common::LAST_LEVEL; level++) {
            CHECK(common::felyne_stage(level) == stages.at(static_cast<std::size_t>(level)));
        }
    }

    void loaded_game_has_save_data(const std::filesystem::path& file) {
        const user_data::loaded_game game = user_data::loaded_game::load(file);
        const std::vector<user_data::material_entry>& materials = game.get_materials();
        CHECK(materials.size() == 744);
        CHECK(std::ranges::is_sorted(materials, {}, &user_data::material_entry::get_item_id));
        CHECK(std::ranges::all_of(materials, [&](const user_data::material_entry& material) {
            return material.get_recipe_count() > 0 && game.item_name(material.get_item_id()) == material.get_name() &&
                   game.item_look(material.get_item_id()) == std::make_pair(material.get_icon(), material.get_colour());
        }));
        const common::sqlite_database database = common::sqlite_database::open_read_only(file);
        common::sqlite_statement indexes = database.prepare("SELECT TYPE, GAME_INDEX, ARMOR_PIECE_ID FROM ARMOR_GAME_INDEXES");
        int rows = 0;
        int matching = 0;
        while (indexes.step()) {
            rows++;
            matching += game.piece_of_game_index(indexes.column_int(0), indexes.column_int(1)) == std::optional<int>(indexes.column_int(2)) ? 1 : 0;
        }
        CHECK(rows == 2091 && matching == rows);
        CHECK(game.piece_of_game_index(1, 100000) == std::nullopt);
        const auto weapon_name = [&](const std::optional<int> id) {
            common::sqlite_statement name = database.prepare("SELECT NAME FROM WEAPON WHERE ID = ?");
            name.bind(1, id.value_or(-1));
            return name.step() ? name.column_text(0) : std::string();
        };
        CHECK(weapon_name(game.weapon_of_game_index(false, 11)) == "Iron Katana \"Grace\"");
        CHECK(weapon_name(game.weapon_of_game_index(true, 293)) == "Abominable Bow II");
        CHECK(game.weapon_of_game_index(true, 100000) == std::nullopt);
        common::sqlite_statement iron = database.prepare("SELECT ID, ICON, COLOR FROM ITEM WHERE NAME = 'Iron Ore'");
        CHECK(iron.step());
        CHECK(game.item_name(iron.column_int(0)) == std::optional<std::string>("Iron Ore"));
        CHECK(game.item_look(iron.column_int(0)) == std::make_optional(std::make_pair(iron.column_int(1), iron.column_int(2))));
        CHECK(game.item_name(0) == std::nullopt && game.item_look(0) == std::nullopt);
        const user_data::save_cipher_data& cipher = game.get_save_cipher();
        CHECK(cipher.get_japan_key().size() == 16 && cipher.get_western_key().size() == 16);
        CHECK(cipher.get_japan_salt().size() == 20 && cipher.get_western_salt().size() == 20);
        CHECK(cipher.get_decode_table().size() == 256);
        CHECK(cipher.get_multiplier_low() == 0x215F && cipher.get_modulus_low() == 0xFF8F);
        CHECK(cipher.get_multiplier_high() == 0xDFA3 && cipher.get_modulus_high() == 0xFFEF);
        CHECK(cipher.get_seed_default_low() == 0x215F && cipher.get_seed_default_high() == 0xDFA3);
    }

    // where the item box of the game sorts the gear, the numbers are read off the code of the game
    void game_data_has_the_box_order(const std::filesystem::path& file) {
        const common::sqlite_database database = common::sqlite_database::open_read_only(file);
        const auto numbers = [&](const std::string& sql) {
            common::sqlite_statement query = database.prepare(sql);
            std::vector<int> out;
            while (query.step()) {
                out.push_back(query.column_int(0));
            }
            return out;
        };
        const std::array<std::vector<int>, 5> pieces = {{{2, 3, 4, 5, 7, 8, 13, 14}, {2, 3, 4, 5, 6, 7, 12, 13}, {2, 3, 4, 5, 6, 7, 12, 13}, {3, 2, 5, 4, 6, 7, 8, 9}, {2, 3, 4, 5, 6, 7, 14, 15}}};
        for (std::size_t type = 0; type < pieces.size(); type++) {
            CHECK(numbers(std::format("SELECT BOX_ORDER FROM ARMOR_GAME_INDEXES WHERE TYPE = {} ORDER BY GAME_INDEX LIMIT 8", type + 1)) == pieces.at(type));
        }
        CHECK(numbers("SELECT BOX_ORDER FROM WEAPON WHERE NOT RANGED ORDER BY GAME_INDEX LIMIT 8") == (std::vector<int>{65, 66, 0, 20, 38, 2, 41, 8}));
        CHECK(numbers("SELECT BOX_ORDER FROM WEAPON WHERE RANGED ORDER BY GAME_INDEX LIMIT 8") == (std::vector<int>{1, 2, 4, 3, 5, 8, 6, 17}));
        CHECK(numbers("SELECT 1 FROM ARMOR_GAME_INDEXES GROUP BY TYPE, BOX_ORDER HAVING COUNT(*) > 1").empty());
        CHECK(numbers("SELECT 1 FROM WEAPON GROUP BY CLASS, BOX_ORDER HAVING COUNT(*) > 1").empty());
    }

    void loaded_game_orders_gear_as_the_box(const std::filesystem::path& file) {
        const user_data::loaded_game game = user_data::loaded_game::load(file);
        const auto order_of = [&game](const std::string& name) { return game.piece_order(piece_id_of(game, name)); };
        CHECK(order_of("Rathalos Helm") < order_of("Leather Armor") && order_of("Rathalos Mail") < order_of("Rathalos Vambraces"));
        CHECK(order_of("Rathalos Vambraces") < order_of("Rathalos Tasset") && order_of("Rathalos Tasset") < order_of("Rathalos Greaves"));
        const common::sqlite_database database = common::sqlite_database::open_read_only(file);
        // a merged piece stands where its first record does
        common::sqlite_statement merged = database.prepare(
            "SELECT g.ARMOR_PIECE_ID, g.TYPE, g.BOX_ORDER, n.ARMOR_PIECE_ID, n.BOX_ORDER FROM ARMOR_GAME_INDEXES g JOIN ARMOR_GAME_INDEXES n ON n.TYPE = g.TYPE AND n.ARMOR_PIECE_ID != g.ARMOR_PIECE_ID"
            " WHERE g.GAME_INDEX = (SELECT MIN(GAME_INDEX) FROM ARMOR_GAME_INDEXES WHERE ARMOR_PIECE_ID = g.ARMOR_PIECE_ID)"
            " AND (SELECT COUNT(*) FROM ARMOR_GAME_INDEXES WHERE ARMOR_PIECE_ID = g.ARMOR_PIECE_ID) = 2"
            " AND n.GAME_INDEX = (SELECT MIN(GAME_INDEX) FROM ARMOR_GAME_INDEXES WHERE ARMOR_PIECE_ID = n.ARMOR_PIECE_ID)");
        int compared = 0;
        bool agree = true;
        while (merged.step()) {
            compared++;
            agree = agree && (game.piece_order(merged.column_int(0)) < game.piece_order(merged.column_int(3))) == (merged.column_int(2) < merged.column_int(4));
        }
        CHECK(compared > 1000 && agree);
        CHECK(!game.piece_order(-1).has_value() && !game.weapon_order(-1).has_value());
    }

    void loaded_game_has_game_order(const std::filesystem::path& file) {
        const user_data::loaded_game game = user_data::loaded_game::load(file);
        const common::sqlite_database database = common::sqlite_database::open_read_only(file);
        common::sqlite_statement pieces = database.prepare(
            "SELECT p.ID, (SELECT MIN(GAME_INDEX) FROM ARMOR_GAME_INDEXES g WHERE g.ARMOR_PIECE_ID = p.ID), "
            "(SELECT COALESCE(MAX(LEVEL), 0) FROM ARMOR_UPGRADES u WHERE u.ARMOR_PIECE_ID = p.ID) FROM ARMOR_PIECES p");
        int piece_rows = 0;
        int piece_matches = 0;
        while (pieces.step()) {
            piece_rows++;
            piece_matches += game.piece_game_index(pieces.column_int(0)) == std::optional<int>(pieces.column_int(1)) &&
                             game.highest_level_of(pieces.column_int(0)) == pieces.column_int(2) ? 1 : 0;
        }
        CHECK(piece_rows == 2075 && piece_matches == piece_rows);
        common::sqlite_statement weapons = database.prepare("SELECT ID, GAME_INDEX FROM WEAPON");
        int weapon_rows = 0;
        int weapon_matches = 0;
        while (weapons.step()) {
            weapon_rows++;
            weapon_matches += game.weapon_game_index(weapons.column_int(0)) == std::optional<int>(weapons.column_int(1)) ? 1 : 0;
        }
        CHECK(weapon_rows == 1502 && weapon_matches == weapon_rows);
        common::sqlite_statement tigrex = database.prepare("SELECT ID FROM ARMOR_PIECES WHERE NAME = 'Tigrex Mail'");
        CHECK(tigrex.step());
        // the step of LEVEL n takes the stored level n - 1 to n, so 0 to 34, the game shows Lv 1 to 35
        CHECK(game.highest_level_of(tigrex.column_int(0)) == 34);
        CHECK(game.piece_game_index(-1) == std::nullopt && game.weapon_game_index(-1) == std::nullopt && game.highest_level_of(-1) == 0);
    }

    void loaded_game_has_icons_and_colours(const std::filesystem::path& file) {
        const user_data::loaded_game game = user_data::loaded_game::load(file);
        // the 36 of the window, 3 statuses and item_<n> for the items
        CHECK(static_cast<int>(game.get_icons().size()) == count_rows(file, "SELECT COUNT(*) + 0 * ? FROM ICONS", 0));
        CHECK(std::ranges::count_if(game.get_icons(), [](const user_data::icon_image& icon) { return !icon.get_name().starts_with("item_") && !icon.get_name().starts_with("monster_"); }) == 36 + 3 + 1);
        CHECK(std::ranges::all_of(game.get_icons(), [](const user_data::icon_image& icon) {
            return icon.get_height() == icon.get_size() && icon.get_pixels().size() == static_cast<std::size_t>(icon.get_width() * icon.get_height() * 4);
        }));
        const common::sqlite_database database = common::sqlite_database::open_read_only(file);
        common::sqlite_statement colour = database.prepare("SELECT ID, COLOR FROM DECORATIONS WHERE NAME = 'Paralysis Jewel'");
        CHECK(colour.step());
        CHECK(game.decoration_colour_of(colour.column_int(0)) == std::optional<int>(colour.column_int(1)));
        CHECK(game.decoration_colour_of(-1) == std::nullopt);
        const std::optional<data_structures::weapon> sword = game.get_weapons().find("Iron Devil");
        CHECK(sword.has_value());
        common::sqlite_statement rarity = database.prepare("SELECT RARITY FROM WEAPON WHERE ID = ?");
        rarity.bind(1, sword->get_id());
        CHECK(rarity.step());
        CHECK(game.weapon_rarity_of(sword->get_id()) == rarity.column_int(0));
        CHECK(game.weapon_rarity_of(-1) == 0);
    }

    // root Guts, group "Sharp" 1 of (Focus, Earplug off), disabled group (Evasion +1)
    user_data::condition_group sample_tree() {
        return {"", std::nullopt, true, {{"Guts"}},
                {{"Sharp", 1, true, {{"Focus"}, {"Earplug", false}}, {}}, {"", std::nullopt, false, {{"Evasion +1"}}, {}}}};
    }

    user_data::search_conditions all_conditions() {
        return {
            {"Guts", "PierceS/PierceBow Up"}, false, false, 2, "Wyvern's Bow",
            data_structures::exclusions({"Rathalos Helm"}, {"Attack Jewel"}, {"Wyvern's Fang"}, 2, 8), 1, 50
        };
    }

    std::vector<user_data::saved_set> two_sets() {
        const user_data::saved_set first({"Helm A", "Mail A", "Vambraces A", "Coil A", "Greaves A"}, 1, {{"Attack Jewel", 2}, {"Guard Jewel", 1}}, {}, 1, 0, 0, 0,
                                         {"Attack Up (Small)", "Guts"});
        // Torso Inc: the same decoration on the plate and elsewhere, counted apart
        const user_data::saved_set second({"Helm B", "Mail B", "Vambraces B", "Coil B", "Greaves B"}, 3, {{"Attack Jewel", 1}}, {{"Attack Jewel", 2}}, 0, 1, 0, 1,
                                          {"PierceS/PierceBow Up"});
        return {first, second};
    }

    // a wrong file for the import says which kind of wrong it is
    void routes_look_alike_wherever_they_begin() {
        using user_data::route_stop;
        const auto route = [](std::vector<route_stop> chain) { return user_data::creature_route({}, true, {}, {}, std::move(chain), user_data::route_sleep(false, std::nullopt)); };
        const user_data::creature_route round = route({{1, {{1, 1}}}, {2, {{2, 1}}}, {3, {{0, 1}}}});
        CHECK(round.looks_like(route({{2, {{1, 1}}}, {3, {{2, 1}}}, {1, {{0, 1}}}})));
        CHECK(!round.looks_like(route({{2, {{2, 1}}}, {3, {{0, 1}}}, {1, {{1, 1}}}})));
        CHECK(!round.looks_like(route({{1, {{1, 1}}}, {2, {{2, 1}}}, {4, {{0, 1}}}})));
        const auto drawn = [&](const double chance) { return route({{1, {{1, chance}, {2, 1 - chance}}}, {2, {{0, 1}}}, {3, {{0, 1}}}}); };
        CHECK(drawn(0.75).looks_like(drawn(0.75)) && !drawn(0.75).looks_like(drawn(0.5)) && !drawn(0.75).looks_like(round));
    }

    void import_errors_have_reasons() {
        const std::filesystem::path directory = fresh_directory("iso-errors");
        int written = 0;
        const auto reason_of = [&](const std::filesystem::path& iso) -> std::optional<iso::iso_error::reason> {
            std::ostringstream log;
            try {
                importer::import_game(iso, directory / ("game-" + std::to_string(written++) + ".sqlite3"), log);
            }
            catch (const iso::iso_error& error) {
                return error.get_reason();
            }
            catch (const std::exception&) {
            }
            return std::nullopt;
        };
        CHECK(reason_of(directory / "none.iso") == iso::iso_error::reason::cannot_open);
        std::ofstream(directory / "zeros.iso", std::ios::binary) << std::string(64 * 2048, '\0');
        CHECK(reason_of(directory / "zeros.iso") == iso::iso_error::reason::not_iso);
        test_support::write_made_up_iso(directory / "empty.iso");
        CHECK(reason_of(directory / "empty.iso") == iso::iso_error::reason::not_fucomplete);
    }

    // the error a call throws, or nothing
    template <typename call>
    std::optional<common::sqlite_error> sqlite_error_of(call&& run) {
        try {
            run();
        }
        catch (const common::sqlite_error& error) {
            return error;
        }
        return std::nullopt;
    }

    // every error becomes a kind of problem, the technical text goes to the details
    // a failed import keeps the old game data, so it never asks to import again
    void problem_of_an_import_does_not_ask_again() {
        using enum notices::problem_kind;
        using notices::notice_subject;
        using notices::problem;
        CHECK(notices::problem_of(common::sqlite_error(SQLITE_CANTOPEN, "x"), notice_subject::iso) == problem(game_data_cannot_open, false, "x"));
        CHECK(notices::problem_of(common::sqlite_error(SQLITE_CORRUPT, "x"), notice_subject::iso) == problem(game_data_damaged, false, "x"));
        CHECK(notices::problem_of(common::sqlite_error(SQLITE_IOERR_WRITE, "x"), notice_subject::iso) == problem(game_data_cannot_write, false, "x"));
    }

    void problem_of_maps_codes() {
        using enum notices::problem_kind;
        using notices::file_use;
        using notices::notice_subject;
        using notices::problem;
        const std::filesystem::path directory = fresh_directory("problem-of");
        std::ofstream(directory / "text.sqlite3") << std::string(4096, 'x');
        const std::optional<common::sqlite_error> notadb = sqlite_error_of([&] {
            common::sqlite_database database = common::sqlite_database::open_read_only(directory / "text.sqlite3");
            (void) database.prepare("PRAGMA user_version").step();
        });
        CHECK(notadb.has_value());
        if (notadb) {
            CHECK(notices::problem_of(*notadb, notice_subject::game_data) == problem(game_data_damaged, true, notadb->what()));
            CHECK(notices::problem_of(*notadb, notice_subject::saved_data) == problem(saved_data_damaged, false, notadb->what()));
        }
        const std::optional<common::sqlite_error> cantopen = sqlite_error_of([&] { (void) common::sqlite_database::open_read_only(directory / "none.sqlite3"); });
        CHECK(cantopen.has_value());
        if (cantopen) {
            CHECK(notices::problem_of(*cantopen, notice_subject::saved_data) == problem(saved_data_cannot_open, false, cantopen->what()));
            CHECK(notices::problem_of(*cantopen, notice_subject::game_data) == problem(game_data_cannot_open, true, cantopen->what()));
        }
        common::sqlite_database holder = common::sqlite_database::open_or_create(directory / "busy.sqlite3");
        holder.execute("CREATE TABLE T (ID INTEGER); BEGIN EXCLUSIVE; INSERT INTO T VALUES (1);");
        const std::optional<common::sqlite_error> busy = sqlite_error_of([&] {
            common::sqlite_database other = common::sqlite_database::open_or_create(directory / "busy.sqlite3");
            other.execute("INSERT INTO T VALUES (2)");
        });
        CHECK(busy.has_value());
        if (busy) {
            CHECK(notices::problem_of(*busy, notice_subject::saved_data, file_use::write) == problem(saved_data_in_use, false, busy->what()));
            CHECK(notices::problem_of(*busy, notice_subject::game_data) == problem(game_data_in_use, false, busy->what()));
        }
        holder.execute("ROLLBACK");
        const auto of_code = [](const int code, const notice_subject subject, const file_use use) { return notices::problem_of(common::sqlite_error(code, "x"), subject, use); };
        CHECK(of_code(SQLITE_READONLY, notice_subject::saved_data, file_use::write) == problem(saved_data_cannot_write, false, "x"));
        CHECK(of_code(SQLITE_PERM, notice_subject::saved_data, file_use::write) == problem(saved_data_cannot_write, false, "x"));
        CHECK(of_code(SQLITE_FULL, notice_subject::game_data, file_use::write) == problem(disk_full, false, "x"));
        CHECK(of_code(SQLITE_FULL, notice_subject::saved_data, file_use::write) == problem(disk_full, false, "x"));
        CHECK(of_code(SQLITE_IOERR_READ, notice_subject::saved_data, file_use::read) == problem(saved_data_cannot_read, false, "x"));
        CHECK(of_code(SQLITE_IOERR_WRITE, notice_subject::saved_data, file_use::write) == problem(saved_data_cannot_write, false, "x"));
        CHECK(of_code(SQLITE_IOERR_READ, notice_subject::game_data, file_use::read) == problem(game_data_cannot_read, true, "x"));
        CHECK(of_code(SQLITE_CORRUPT, notice_subject::game_data, file_use::read) == problem(game_data_damaged, true, "x"));
        CHECK(notices::problem_of(std::runtime_error("x"), notice_subject::game_data) == problem(game_data_cannot_read, true, "x"));
        // the import
        for (const auto& [why, kind] : {std::pair(iso::iso_error::reason::cannot_open, iso_cannot_open), std::pair(iso::iso_error::reason::not_iso, not_iso),
                                        std::pair(iso::iso_error::reason::not_fucomplete, not_fucomplete)}) {
            CHECK(notices::problem_of(iso::iso_error(why, "t"), notice_subject::iso) == problem(kind, false, "t"));
        }
        CHECK(notices::problem_of(std::runtime_error("t"), notice_subject::iso) == problem(import_failed, false, "t"));
        CHECK(of_code(SQLITE_FULL, notice_subject::iso, file_use::read) == problem(disk_full, false, "x"));
        CHECK(of_code(SQLITE_READONLY, notice_subject::iso, file_use::read) == problem(game_data_cannot_write, false, "x"));
        CHECK(notices::problem_of(std::runtime_error("t"), notice_subject::save_file) == problem(save_cannot_read, false, "t"));
        CHECK(of_code(SQLITE_READONLY, notice_subject::save_file, file_use::write) == problem(saved_data_cannot_write, false, "x"));
        // a run
        CHECK(notices::problem_of(std::bad_alloc(), notice_subject::search) == problem(search_failed, false, std::bad_alloc().what()));
    }

    void made_up_game_loads() {
        const std::filesystem::path file = fresh_directory("made-up-game") / "game-č.sqlite3";
        test_support::write_made_up_game(file);
        const user_data::loaded_game game = user_data::loaded_game::load(file);
        CHECK(game.get_data().get_skills().size() == 11);
        CHECK(game.get_data().get_decorations().size() == 2);
        CHECK(game.piece_of_game_index(1, 0).has_value() && game.piece_of_game_index(5, 1).has_value());
        CHECK(!game.piece_of_game_index(1, 2).has_value());
        CHECK(game.get_weapons().find("Test Sword").has_value() && game.get_weapons().find("Test Bow").has_value());
        CHECK(game.item_name(1) == std::optional<std::string>("Test Ore"));
        // icons and colours the game has: Iron Ore, Attack Jewel and Guts Jewel
        CHECK(game.item_look(1) == std::optional(std::pair(27, 0xA0A0A0)));
        CHECK(game.item_look(2) == std::optional(std::pair(43, 0xFF5D5D)));
        CHECK(game.item_look(3) == std::optional(std::pair(43, 0xED93A4)));
        const std::vector<data_structures::decoration>& decorations = game.get_data().get_decorations();
        CHECK(std::ranges::all_of(decorations, [&](const data_structures::decoration& jewel) {
            return game.decoration_colour_of(jewel.get_id()) == std::optional(jewel.get_name() == "Attack Jewel" ? 0xFF5D5D : 0xED93A4);
        }));
        // as in the game, the Guts Jewel takes a point of MixSucRate (skill 11)
        const std::map<int, int> guts_points = {{10, 1}, {11, -1}};
        const auto guts = std::ranges::find(decorations, std::string("Guts Jewel"), &data_structures::decoration::get_name);
        CHECK(guts != decorations.end() && guts->get_skills_with_points() == guts_points);
    }

    // no slots on the pieces and none on the weapon, so each skill has one set
    void made_up_game_has_one_set_per_skill() {
        const std::filesystem::path file = fresh_directory("made-up-search") / "game.sqlite3";
        test_support::write_made_up_game(file);
        const user_data::loaded_game game = user_data::loaded_game::load(file);
        const auto sets_for = [&](const std::vector<std::string>& thresholds) {
            const user_data::search_conditions conditions(thresholds, false, true, 0, "", data_structures::exclusions(), 1000, 100);
            user_data::live_results live(100);
            return user_data::run_search(conditions, game, live).get_sets();
        };
        const std::vector<data_structures::armor_set> attack = sets_for({"Attack Up (Small)"});
        CHECK(attack.size() == 1);
        CHECK(!attack.empty() && attack.at(0).get_helmet()->get_name() == "Attack Helm" && attack.at(0).get_leggings()->get_name() == "Attack Greaves");
        const std::vector<data_structures::armor_set> guts = sets_for({"Guts"});
        CHECK(guts.size() == 1);
        CHECK(!guts.empty() && guts.at(0).get_plate()->get_name() == "Guts Mail");
        CHECK(sets_for({"Attack Up (Small)", "Guts"}).empty());
    }

    void test_save_and_load_keep_everything() {
        const std::filesystem::path file = fresh_directory("save-and-load") / "user-data.sqlite3";
        user_data::saved_searches store = user_data::saved_searches::open(file);
        const int id = store.save("2026-11-09T10:00:00Z", "Test", all_conditions(), two_sets());
        const std::optional<user_data::saved_search> loaded = store.load(id);
        CHECK(loaded.has_value());
        if (!loaded.has_value()) {
            return;
        }
        CHECK(loaded->get_id() == id);
        CHECK(loaded->get_saved_at() == "2026-11-09T10:00:00Z");
        CHECK(loaded->get_conditions() == all_conditions());
        CHECK(loaded->get_sets() == two_sets());
        CHECK(loaded->get_sets().at(1).get_plate_decorations().at(0).second == 2 && loaded->get_sets().at(1).get_equipped_decorations().at(0).second == 1);
        // a search without a weapon name and without sets
        const user_data::search_conditions plain({"Focus"}, true, true, 0, "", data_structures::exclusions(), 1000, 100);
        const int plain_id = store.save("2026-11-09T11:00:00Z", "Test", plain, {});
        CHECK(store.load(plain_id)->get_conditions() == plain);
        CHECK(store.load(plain_id)->get_sets().empty());
        CHECK(!store.load(plain_id + 100).has_value());
    }

    void test_list_and_remove() {
        const std::filesystem::path file = fresh_directory("list-and-remove") / "user-data.sqlite3";
        user_data::saved_searches store = user_data::saved_searches::open(file);
        const user_data::search_conditions gunner({"Guts", "Focus"}, false, true, 3, "", data_structures::exclusions(), 1000, 100);
        const user_data::search_conditions named({"Guts"}, true, false, 1, "Iron Sword", data_structures::exclusions(), 1000, 100);
        const int oldest = store.save("2026-11-08T09:00:00Z", "Test", named, two_sets());
        const int newest = store.save("2026-11-09T09:00:00Z", "Test", gunner, {});
        const int same_time = store.save("2026-11-08T09:00:00Z", "Test", gunner, {});
        const std::vector<user_data::search_summary> listed = store.list();
        CHECK(listed.size() == 3);
        if (listed.size() == 3) {
            CHECK(listed.at(0).get_id() == newest && listed.at(1).get_id() == same_time && listed.at(2).get_id() == oldest);
            CHECK(listed.at(0).get_saved_at() == "2026-11-09T09:00:00Z");
            CHECK(listed.at(0).get_conditions() == gunner && listed.at(2).get_conditions() == named);
        }
        store.remove(oldest);
        CHECK(store.list().size() == 2);
        CHECK(!store.load(oldest).has_value());
        for (const std::string table : {"SAVED_SEARCHES WHERE ID", "SEARCH_NAMES WHERE SEARCH_ID", "SAVED_SETS WHERE SEARCH_ID", "SET_DECORATIONS WHERE SEARCH_ID",
                                        "SET_THRESHOLDS WHERE SEARCH_ID"}) {
            CHECK(count_rows(file, "SELECT COUNT(*) FROM " + table + " = ?", oldest) == 0);
        }
        CHECK(count_rows(file, "SELECT COUNT(*) FROM SAVED_SEARCHES WHERE ID = ?", newest) == 1);
    }

    void test_summary_has_conditions_and_count() {
        user_data::saved_searches store = user_data::saved_searches::open(fresh_directory("summary-conditions") / "user-data.sqlite3");
        const user_data::search_conditions named({"Guts"}, true, false, 1, "Iron Sword", data_structures::exclusions(), 1000, 100);
        const user_data::search_conditions plain({"Focus"}, false, true, 3, "", data_structures::exclusions(), 1000, 100);
        (void) store.save("2026-11-09T09:00:00Z", "With sets", named, two_sets());
        (void) store.save("2026-11-08T09:00:00Z", "Without sets", plain, {});
        const std::vector<user_data::search_summary> listed = store.list();
        CHECK(listed.size() == 2);
        if (listed.size() == 2) {
            CHECK(listed.at(0).get_conditions() == named);
            CHECK(listed.at(0).get_set_count() == two_sets().size());
            CHECK(listed.at(1).get_conditions() == plain);
            CHECK(listed.at(1).get_set_count() == 0);
        }
    }

    void test_rename_search() {
        user_data::saved_searches store = user_data::saved_searches::open(fresh_directory("rename-search") / "user-data.sqlite3");
        const user_data::search_conditions plain({"Focus"}, true, true, 0, "", data_structures::exclusions(), 1000, 100);
        const int id = store.save("2026-11-09T11:00:00Z", "Old", plain, {});
        store.rename(id, "New");
        CHECK(store.list().at(0).get_name() == "New");
        CHECK(store.load(id)->get_name() == "New");
        CHECK(store.load(id)->get_saved_at() == "2026-11-09T11:00:00Z");
    }

    void test_user_file_versions() {
        const std::filesystem::path directory = fresh_directory("versions");
        {
            (void) user_data::user_file::open(directory / "new.sqlite3");
        }
        CHECK(count_rows(directory / "new.sqlite3", "SELECT user_version + 0 * ? FROM pragma_user_version", 0) == user_data::user_file::VERSION);
        CHECK(user_data::user_file::VERSION == 14);
        // opening again keeps what is there
        {
            user_data::saved_searches again = user_data::saved_searches::open(directory / "new.sqlite3");
            (void) again.save("2026-11-09T12:00:00Z", "Test", all_conditions(), {});
        }
        CHECK(user_data::saved_searches::open(directory / "new.sqlite3").list().size() == 1);

        const std::filesystem::path newer = directory / "newer.sqlite3";
        {
            common::sqlite_database database = common::sqlite_database::create_new(newer);
            database.execute(std::format("CREATE TABLE FUTURE (ID INTEGER); PRAGMA user_version = {}", user_data::user_file::VERSION + 1));
        }
        const std::string before = bytes_of(newer);
        int version = 0;
        try {
            (void) user_data::user_file::open(newer);
        }
        catch (const user_data::newer_file_error& error) {
            version = error.get_version();
        }
        CHECK(version == user_data::user_file::VERSION + 1);
        CHECK(bytes_of(newer) == before);

        const std::filesystem::path garbage = directory / "garbage.sqlite3";
        std::ofstream(garbage) << "not a database";
        CHECK(throws([&] { (void) user_data::user_file::open(garbage); }));
        CHECK(bytes_of(garbage) == "not a database");
    }
    // each kind of records refuses a file of a newer program and leaves it as it is
    void test_records_refuse_a_newer_file() {
        const std::filesystem::path newer = fresh_directory("records_newer") / "newer.sqlite3";
        {
            common::sqlite_database database = common::sqlite_database::create_new(newer);
            database.execute("CREATE TABLE FUTURE (ID INTEGER); PRAGMA user_version = " + std::to_string(user_data::user_file::VERSION + 1));
        }
        const std::string before = bytes_of(newer);
        const auto refuses = [](const std::function<void()>& open) {
            try {
                open();
            }
            catch (const user_data::newer_file_error&) {
                return true;
            }
            return false;
        };
        CHECK(refuses([&] { (void) user_data::saved_searches::open(newer); }));
        CHECK(refuses([&] { (void) user_data::current_search::open(newer); }));
        CHECK(refuses([&] { (void) user_data::owned_records::open(newer); }));
        CHECK(refuses([&] { (void) user_data::goal_records::open(newer); }));
        CHECK(bytes_of(newer) == before);
    }

    void test_saved_search_keeps_its_name() {
        user_data::saved_searches store = user_data::saved_searches::open(fresh_directory("name") / "user-data.sqlite3");
        const int id = store.save("2026-11-09T10:00:00Z", "Gunner status", all_conditions(), two_sets());
        CHECK(store.load(id)->get_name() == "Gunner status");
        CHECK(store.list().size() == 1 && store.list().at(0).get_name() == "Gunner status");
    }

    // names are not unique, the time tells two searches of one name apart
    void test_same_name_keeps_both() {
        user_data::saved_searches store = user_data::saved_searches::open(fresh_directory("same-name") / "user-data.sqlite3");
        const int older = store.save("2026-11-09T10:00:00Z", "Same", all_conditions(), {});
        const int newer = store.save("2026-11-09T11:00:00Z", "Same", all_conditions(), {});
        const std::vector<user_data::search_summary> listed = store.list();
        CHECK(listed.size() == 2);
        if (listed.size() == 2) {
            CHECK(listed.at(0).get_id() == newer && listed.at(1).get_id() == older);
            CHECK(listed.at(0).get_name() == "Same" && listed.at(1).get_name() == "Same");
        }
    }

    void test_suggested_name_lists_the_thresholds() {
        const user_data::search_conditions conditions({"Guts", "Focus"}, false, true, 3, "", data_structures::exclusions(), 1000, 100);
        CHECK(conditions.suggested_name() == "Guts, Focus");
    }

    // a file the first version of the window wrote, its searches get a name from their thresholds
    void test_version_1_file_is_upgraded() {
        const std::filesystem::path file = fresh_directory("upgrade") / "user-data.sqlite3";
        {
            common::sqlite_database database = common::sqlite_database::create_new(file);
            write_version(database, 1);
            database.execute("INSERT INTO SAVED_SEARCHES (ID, SAVED_AT, BLADEMASTER, MALE, WEAPON_DECORATION_SLOTS, WEAPON_NAME, MIN_RARITY, MAX_RARITY, MAX_NEGATIVE_THRESHOLDS, "
                             "MAX_SOLUTIONS) VALUES (7, '2026-11-09T09:00:00Z', 0, 1, 3, '', 1, 10, 1000, 100)");
            database.execute("INSERT INTO SEARCH_NAMES (SEARCH_ID, KIND, POSITION, NAME) VALUES (7, 'threshold', 2, 'Guts'), (7, 'threshold', 0, 'Focus'), "
                             "(7, 'threshold', 1, 'Attack Up (Small)')");
            database.execute("INSERT INTO SAVED_SETS (SEARCH_ID, POSITION, HELMET, PLATE, GAUNTLETS, WAIST, LEGGINGS, WEAPON_DECORATION_SLOTS, FREE_1_SLOTS, FREE_2_SLOTS, "
                             "FREE_3_SLOTS, FREE_PLATE_SLOTS) VALUES (7, 0, 'Helm A', 'Mail A', 'Vambraces A', 'Coil A', 'Greaves A', 3, 1, 0, 0, 0)");
            database.execute("INSERT INTO SET_DECORATIONS (SEARCH_ID, SET_POSITION, ON_PLATE, NAME, COUNT) VALUES (7, 0, 0, 'Guts Jewel', 2)");
            database.execute("INSERT INTO SET_THRESHOLDS (SEARCH_ID, SET_POSITION, POSITION, NAME) VALUES (7, 0, 0, 'Guts')");
        }
        const user_data::saved_searches store = user_data::saved_searches::open(file);
        CHECK(count_rows(file, "SELECT user_version + 0 * ? FROM pragma_user_version", 0) == user_data::user_file::VERSION);
        const std::vector<user_data::search_summary> listed = store.list();
        CHECK(listed.size() == 1 && listed.at(0).get_name() == "Focus, Attack Up (Small), Guts");
        const std::vector<user_data::saved_set> expected = {
            user_data::saved_set({"Helm A", "Mail A", "Vambraces A", "Coil A", "Greaves A"}, 3, {{"Guts Jewel", 2}}, {}, 1, 0, 0, 0, {"Guts"}),
        };
        CHECK(store.load(7)->get_sets() == expected);
        CHECK(store.load(7)->get_conditions().wanted_thresholds() == std::vector<std::string>({"Focus", "Attack Up (Small)", "Guts"}));
    }

    // after ANALYZE (or PRAGMA optimize) SQLite scans SEARCH_NAMES in insertion order, the name must still follow the positions
    void test_version_1_name_follows_positions_after_analyze() {
        const std::filesystem::path file = fresh_directory("upgrade-analyzed") / "user-data.sqlite3";
        {
            common::sqlite_database database = common::sqlite_database::create_new(file);
            write_version(database, 1);
            database.execute("INSERT INTO SAVED_SEARCHES (ID, SAVED_AT, BLADEMASTER, MALE, WEAPON_DECORATION_SLOTS, WEAPON_NAME, MIN_RARITY, MAX_RARITY, MAX_NEGATIVE_THRESHOLDS, "
                             "MAX_SOLUTIONS) VALUES (7, '2026-11-09T09:00:00Z', 0, 1, 3, '', 1, 10, 1000, 100)");
            database.execute("INSERT INTO SEARCH_NAMES (SEARCH_ID, KIND, POSITION, NAME) VALUES (7, 'threshold', 2, 'Guts'), (7, 'threshold', 0, 'Focus'), "
                             "(7, 'threshold', 1, 'Attack Up (Small)')");
            database.execute("ANALYZE");
        }
        CHECK(count_rows(file, "SELECT COUNT(*) + 0 * ? FROM sqlite_stat1", 0) > 0);
        const std::vector<user_data::search_summary> listed = user_data::saved_searches::open(file).list();
        CHECK(listed.size() == 1 && listed.at(0).get_name() == "Focus, Attack Up (Small), Guts");
    }

    // the window keeps what the form holds without the player saving it
    void test_current_search_round_trip() {
        const std::filesystem::path file = fresh_directory("current") / "user-data.sqlite3";
        const user_data::search_conditions other({"Focus"}, true, true, 0, "", data_structures::exclusions({"Kirin Piercing"}, {}, {}, 1, 10), 1000, 100);
        {
            user_data::current_search store = user_data::current_search::open(file);
            CHECK(!store.load_current().has_value());
            store.save_current(all_conditions());
        }
        user_data::current_search store = user_data::current_search::open(file);
        CHECK(store.load_current() == all_conditions());
        store.save_current(other);
        CHECK(store.load_current() == other);
        CHECK(count_rows(file, "SELECT COUNT(*) + 0 * ? FROM CURRENT_SEARCH", 0) == 1);
    }

    void only_reachable_is_saved() {
        const std::filesystem::path file = fresh_directory("only-reachable") / "user-data.sqlite3";
        CHECK(!all_conditions().is_only_reachable());
        const user_data::search_conditions reachable = all_conditions().with_only_reachable(true);
        CHECK(reachable.is_only_reachable() && reachable != all_conditions() && reachable.with_only_reachable(false) == all_conditions());
        user_data::saved_searches searches = user_data::saved_searches::open(file);
        user_data::current_search current_rows = user_data::current_search::open(file);
        const int id = searches.save("2026-12-25T10:00:00Z", "Reach", reachable, {});
        const int other = searches.save("2026-12-25T10:00:00Z", "All", all_conditions(), {});
        CHECK(searches.load(id)->get_conditions() == reachable && searches.load(id)->get_name() == "Reach");
        CHECK(searches.load(other)->get_conditions() == all_conditions());
        current_rows.save_current(reachable);
        CHECK(current_rows.load_current() == reachable);
        current_rows.save_current(all_conditions());
        CHECK(current_rows.load_current() == all_conditions());
    }

    void left_out_names_join_the_exclusions() {
        const user_data::search_conditions wider = all_conditions().with_only_reachable(true).with_left_out({"rathalos helm", "Bone Mail"}, {"Guts Jewel", "Attack Jewel"});
        CHECK(wider.get_excluded() == data_structures::exclusions({"Rathalos Helm", "Bone Mail"}, {"Attack Jewel", "Guts Jewel"}, {"Wyvern's Fang"}, 2, 8));
        CHECK(wider.is_only_reachable() && wider.get_condition() == all_conditions().get_condition() && wider.get_max_solutions() == 50);
        CHECK(all_conditions().with_left_out({}, {}) == all_conditions());
    }

    void test_current_search_is_not_listed() {
        const std::filesystem::path store_file = fresh_directory("current-not-listed") / "user-data.sqlite3";
        user_data::current_search current_rows = user_data::current_search::open(store_file);
        user_data::saved_searches searches = user_data::saved_searches::open(store_file);
        current_rows.save_current(all_conditions());
        CHECK(searches.list().empty());
    }

    // a file of version 2 keeps its searches and has no current search yet
    void test_version_2_file_upgrades_to_3() {
        const std::filesystem::path file = fresh_directory("upgrade-2") / "user-data.sqlite3";
        {
            common::sqlite_database database = common::sqlite_database::create_new(file);
            write_version(database, 2);
            database.execute("INSERT INTO SAVED_SEARCHES (ID, SAVED_AT, BLADEMASTER, MALE, WEAPON_DECORATION_SLOTS, WEAPON_NAME, MIN_RARITY, MAX_RARITY, MAX_NEGATIVE_THRESHOLDS, "
                             "MAX_SOLUTIONS, NAME) VALUES (3, '2026-11-09T09:00:00Z', 1, 1, 2, '', 1, 10, 1000, 100, 'Kept')");
            database.execute("INSERT INTO SEARCH_NAMES (SEARCH_ID, KIND, POSITION, NAME) VALUES (3, 'threshold', 0, 'Guts')");
        }
        CHECK(count_rows(file, "SELECT user_version + 0 * ? FROM pragma_user_version", 0) == 2);
        const user_data::saved_searches searches = user_data::saved_searches::open(file);
        const user_data::current_search current_rows = user_data::current_search::open(file);
        CHECK(count_rows(file, "SELECT user_version + 0 * ? FROM pragma_user_version", 0) == user_data::user_file::VERSION);
        CHECK(searches.list().size() == 1 && searches.list().at(0).get_name() == "Kept");
        CHECK(searches.load(3)->get_conditions().wanted_thresholds() == std::vector<std::string>({"Guts"}));
        CHECK(!searches.load(3)->get_conditions().is_only_reachable());
        CHECK(!current_rows.load_current().has_value());
    }

    // groups, names, counts and switches come back as they were saved
    void test_tree_round_trip() {
        const std::filesystem::path file = fresh_directory("tree") / "user-data.sqlite3";
        const user_data::search_conditions conditions(sample_tree(), true, false, 1, "", data_structures::exclusions({"Kirin Piercing"}, {}, {}, 1, 10), 2, 50);
        {
            user_data::saved_searches searches = user_data::saved_searches::open(file);
            user_data::current_search current_rows = user_data::current_search::open(file);
            const int id = searches.save("2026-11-15T10:00:00Z", "Tree", conditions, two_sets());
            CHECK(searches.load(id).has_value() && searches.load(id)->get_conditions() == conditions);
            CHECK(searches.list().size() == 1 && searches.list().at(0).get_conditions().suggested_name().starts_with("Guts, Sharp"));
            current_rows.save_current(conditions);
        }
        CHECK(user_data::current_search::open(file).load_current() == conditions);
        // a deeper tree, groups before and after leaves of the same parent
        const user_data::condition_group deep("", std::nullopt, true, {{"Guts"}, {"Focus", false}},
                                              {{"A", 2, true, {{"Earplug"}}, {{"", 1, false, {{"Evasion +1"}, {"Evasion +2"}}, {}}, {"B", std::nullopt, true, {}, {}}}}});
        const user_data::search_conditions deeper(deep, false, true, 0, "", data_structures::exclusions(), 1000, 100);
        user_data::current_search current_rows = user_data::current_search::open(file);
        user_data::saved_searches searches = user_data::saved_searches::open(file);
        current_rows.save_current(deeper);
        CHECK(current_rows.load_current() == deeper);
        CHECK(searches.load(searches.save("2026-11-15T11:00:00Z", "Deep", deeper, {}))->get_conditions() == deeper);
    }

    // the thresholds of version 3 become the leaves of the top in their order, the exclusions stay
    void test_version_3_file_upgrades_to_4() {
        const std::filesystem::path file = fresh_directory("upgrade-3") / "user-data.sqlite3";
        {
            common::sqlite_database database = common::sqlite_database::create_new(file);
            write_version(database, 3);
            database.execute("INSERT INTO SAVED_SEARCHES (ID, SAVED_AT, BLADEMASTER, MALE, WEAPON_DECORATION_SLOTS, WEAPON_NAME, MIN_RARITY, MAX_RARITY, MAX_NEGATIVE_THRESHOLDS, "
                             "MAX_SOLUTIONS, NAME) VALUES (3, '2026-11-09T09:00:00Z', 1, 1, 2, '', 1, 10, 1000, 100, 'Kept')");
            database.execute("INSERT INTO SEARCH_NAMES (SEARCH_ID, KIND, POSITION, NAME) VALUES (3, 'threshold', 1, 'Focus'), (3, 'threshold', 0, 'Guts'), "
                             "(3, 'excluded_piece', 0, 'Kirin Piercing')");
            database.execute("INSERT INTO CURRENT_SEARCH (ID, BLADEMASTER, MALE, WEAPON_DECORATION_SLOTS, WEAPON_NAME, MIN_RARITY, MAX_RARITY, MAX_NEGATIVE_THRESHOLDS, "
                             "MAX_SOLUTIONS) VALUES (1, 1, 1, 0, '', 1, 10, 1000, 100)");
            database.execute("INSERT INTO CURRENT_SEARCH_NAMES (KIND, POSITION, NAME) VALUES ('threshold', 0, 'Focus'), ('excluded_piece', 0, 'Kirin Piercing')");
        }
        const user_data::saved_searches searches = user_data::saved_searches::open(file);
        const user_data::current_search current_rows = user_data::current_search::open(file);
        CHECK(count_rows(file, "SELECT user_version + 0 * ? FROM pragma_user_version", 0) == user_data::user_file::VERSION);
        const std::optional<user_data::saved_search> kept = searches.load(3);
        CHECK(kept.has_value() && kept->get_conditions().get_condition() == user_data::condition_group::all_of({"Guts", "Focus"}));
        CHECK(kept.has_value() && kept->get_conditions().get_excluded().get_piece_names() == std::vector<std::string>({"Kirin Piercing"}));
        CHECK(count_rows(file, "SELECT COUNT(*) FROM SEARCH_NAMES WHERE KIND = 'threshold' AND SEARCH_ID = ?", 3) == 0);
        const std::optional<user_data::search_conditions> current = current_rows.load_current();
        CHECK(current.has_value() && current->get_condition() == user_data::condition_group::all_of({"Focus"}));
        CHECK(current.has_value() && current->get_excluded().get_piece_names() == std::vector<std::string>({"Kirin Piercing"}));
    }

    void version_4_file_upgrades_to_5() {
        const std::filesystem::path file = fresh_directory("upgrade-4") / "user-data.sqlite3";
        {
            common::sqlite_database database = common::sqlite_database::create_new(file);
            write_version(database, 4);
            database.execute("INSERT INTO SAVED_SEARCHES (ID, SAVED_AT, BLADEMASTER, MALE, WEAPON_DECORATION_SLOTS, WEAPON_NAME, MIN_RARITY, MAX_RARITY, MAX_NEGATIVE_THRESHOLDS, "
                             "MAX_SOLUTIONS, NAME) VALUES (3, '2026-11-15T09:00:00Z', 1, 1, 2, '', 1, 10, 1000, 100, 'Kept')");
            database.execute("INSERT INTO SEARCH_CONDITION VALUES (3, 0, NULL, 0, 1, '', NULL, 1), (3, 1, 0, 0, 0, 'Guts', NULL, 1)");
        }
        const user_data::saved_searches searches = user_data::saved_searches::open(file);
        const user_data::owned_records owned_rows = user_data::owned_records::open(file);
        CHECK(count_rows(file, "SELECT user_version + 0 * ? FROM pragma_user_version", 0) == user_data::user_file::VERSION);
        const std::optional<user_data::saved_search> kept = searches.load(3);
        CHECK(kept.has_value() && kept->get_conditions().get_condition() == user_data::condition_group::all_of({"Guts"}));
        const user_data::owned_list owned = owned_rows.load_owned();
        CHECK(owned.get_materials().empty() && owned.get_decorations().empty() && owned.get_armor().empty() && owned.get_weapons().empty());
        CHECK(!owned_rows.load_save_source().has_value());
    }

    void version_5_file_upgrades_to_6() {
        const std::filesystem::path file = fresh_directory("upgrade-5") / "user-data.sqlite3";
        {
            common::sqlite_database database = common::sqlite_database::create_new(file);
            write_version(database, 5);
            database.execute("INSERT INTO SAVED_SEARCHES (ID, SAVED_AT, BLADEMASTER, MALE, WEAPON_DECORATION_SLOTS, WEAPON_NAME, MIN_RARITY, MAX_RARITY, MAX_NEGATIVE_THRESHOLDS, "
                             "MAX_SOLUTIONS, NAME) VALUES (3, '2026-11-15T09:00:00Z', 1, 1, 2, '', 1, 10, 1000, 100, 'Kept')");
            database.execute("INSERT INTO SEARCH_CONDITION VALUES (3, 0, NULL, 0, 1, '', NULL, 1), (3, 1, 0, 0, 0, 'Guts', NULL, 1)");
            database.execute("INSERT INTO OWNED_MATERIALS VALUES ('Iron Ore', 4)");
        }
        const user_data::saved_searches searches = user_data::saved_searches::open(file);
        const user_data::owned_records owned_rows = user_data::owned_records::open(file);
        const user_data::goal_records goal_rows = user_data::goal_records::open(file);
        CHECK(count_rows(file, "SELECT user_version + 0 * ? FROM pragma_user_version", 0) == user_data::user_file::VERSION);
        CHECK(searches.load(3).has_value());
        CHECK(owned_rows.load_owned().get_materials().size() == 1);
        CHECK(goal_rows.load_goals().empty());
    }

    // the list and the save of a version 6 file stay, the money is not known
    void version_6_file_upgrades_to_7() {
        const std::filesystem::path file = fresh_directory("upgrade-6") / "user-data.sqlite3";
        {
            common::sqlite_database database = common::sqlite_database::create_new(file);
            write_version(database, 6);
            database.execute("INSERT INTO OWNED_MATERIALS VALUES ('Iron Ore', 4)");
            database.execute("INSERT INTO SAVE_SOURCE VALUES (1, '/saves/MHP2NDG.BIN', 1, 'Papac', '2026-11-16T10:00:00Z')");
        }
        const user_data::owned_records owned_rows = user_data::owned_records::open(file);
        CHECK(count_rows(file, "SELECT user_version + 0 * ? FROM pragma_user_version", 0) == user_data::user_file::VERSION);
        const user_data::owned_list owned = owned_rows.load_owned();
        CHECK(owned.get_materials().size() == 1 && !owned.get_money().has_value());
        CHECK(owned_rows.load_save_source().has_value());
    }

    // the progress of a version 13 file stays, the cleared quests are not known until the next reading
    void file_of_version_13_has_no_cleared_quests() {
        const std::filesystem::path file = fresh_directory("upgrade-13") / "user-data.sqlite3";
        {
            common::sqlite_database database = common::sqlite_database::create_new(file);
            write_version(database, 13);
            database.execute("INSERT INTO OWNED_HUNTER (ID, MONEY, SEX, LEVEL) VALUES (1, 1026, 1, 7)");
        }
        const user_data::owned_list owned = user_data::owned_records::open(file).load_owned();
        CHECK(owned.get_progress().has_value() && owned.get_progress()->get_level() == 7 && owned.get_progress()->get_cleared().empty());
    }

    // the money of a version 7 file stays, the sex is not known until the next reading
    void version_7_file_upgrades_to_8() {
        const std::filesystem::path file = fresh_directory("upgrade-7") / "user-data.sqlite3";
        {
            common::sqlite_database database = common::sqlite_database::create_new(file);
            write_version(database, 7);
            database.execute("INSERT INTO OWNED_MONEY VALUES (1, 1026)");
        }
        const user_data::owned_records owned_rows = user_data::owned_records::open(file);
        CHECK(count_rows(file, "SELECT user_version + 0 * ? FROM pragma_user_version", 0) == user_data::user_file::VERSION);
        const user_data::owned_list owned = owned_rows.load_owned();
        CHECK(owned.get_money() == 1026 && !owned.get_sex().has_value());
    }

    // the list of a version 8 file stays, what the hunter obtained is not known until the next reading
    void file_of_version_8_has_no_progress() {
        const std::filesystem::path file = fresh_directory("upgrade-8") / "user-data.sqlite3";
        {
            common::sqlite_database database = common::sqlite_database::create_new(file);
            write_version(database, 8);
            database.execute("INSERT INTO OWNED_HUNTER VALUES (1, 1026, 1)");
            database.execute("INSERT INTO OWNED_MATERIALS VALUES ('Iron Ore', 4)");
        }
        const user_data::owned_list owned = user_data::owned_records::open(file).load_owned();
        CHECK(count_rows(file, "SELECT user_version + 0 * ? FROM pragma_user_version", 0) == user_data::user_file::VERSION);
        CHECK(owned.get_money() == 1026 && owned.get_sex() == search_logic::hunter_sex::female && owned.get_materials().size() == 1);
        CHECK(!owned.get_progress().has_value());
    }

    // the searches of a version 9 file stay, no monster is chosen
    void file_of_version_9_has_no_monster() {
        const std::filesystem::path file = fresh_directory("upgrade-9") / "user-data.sqlite3";
        {
            common::sqlite_database database = common::sqlite_database::create_new(file);
            write_version(database, 9);
            database.execute("INSERT INTO SAVED_SEARCHES (SAVED_AT, NAME, BLADEMASTER, MALE, WEAPON_DECORATION_SLOTS, WEAPON_NAME, MIN_RARITY, MAX_RARITY, "
                             "MAX_NEGATIVE_THRESHOLDS, MAX_SOLUTIONS) VALUES ('2026-12-26T10:00:00Z', 'Old', 1, 1, 0, '', 1, 10, 0, 100)");
        }
        CHECK(user_data::chosen_monster::open(file).load() == user_data::hunted_monster());
        CHECK(count_rows(file, "SELECT user_version + 0 * ? FROM pragma_user_version", 0) == user_data::user_file::VERSION);
        const auto searches = user_data::saved_searches::open(file).list();
        CHECK(searches.size() == 1 && searches.front().get_name() == "Old");
    }

    void chosen_monster_is_kept() {
        const std::filesystem::path file = fresh_directory("monster") / "user-data.sqlite3";
        using user_data::hunt_rank;
        using user_data::hunted_monster;
        const auto kept = [&] { return user_data::chosen_monster::open(file).load(); };
        CHECK(kept() == hunted_monster(std::nullopt, hunt_rank::g));
        // the rank stays without a monster
        for (const hunted_monster& one : {hunted_monster("Rathian", hunt_rank::g), hunted_monster("Tigrex", hunt_rank::low), hunted_monster(std::nullopt, hunt_rank::high)}) {
            user_data::chosen_monster::open(file).save(one);
            CHECK(kept() == one);
            CHECK(!kept().uses_close_coating());
        }
        user_data::chosen_monster::open(file).save(hunted_monster("Rathian", hunt_rank::high, true));
        CHECK(kept() == hunted_monster("Rathian", hunt_rank::high, true) && kept().uses_close_coating());
        CHECK(kept() != hunted_monster("Rathian", hunt_rank::high));
        CHECK(kept().has_attacks());
        for (const bool close : {false, true}) {
            user_data::chosen_monster::open(file).save(hunted_monster("Rathian", hunt_rank::high, close, false));
            CHECK(kept() == hunted_monster("Rathian", hunt_rank::high, close, false) && !kept().has_attacks());
            CHECK(kept() != hunted_monster("Rathian", hunt_rank::high, close));
        }
    }

    // the monster and the rank of a version 11 file stay, Close Range Coating is not asked for
    void file_of_version_11_keeps_its_monster() {
        const std::filesystem::path file = fresh_directory("upgrade-11") / "user-data.sqlite3";
        {
            common::sqlite_database database = common::sqlite_database::create_new(file);
            write_version(database, 11);
            database.execute("INSERT INTO CHOSEN_MONSTER (ID, NAME, RANK) VALUES (1, 'Tigrex', 2)");
        }
        const user_data::hunted_monster kept = user_data::chosen_monster::open(file).load();
        CHECK(kept == user_data::hunted_monster("Tigrex", user_data::hunt_rank::high) && !kept.uses_close_coating());
        CHECK(count_rows(file, "SELECT user_version + 0 * ? FROM pragma_user_version", 0) == user_data::user_file::VERSION);
    }

    // everything chosen in a version 12 file stays and the monster attacks, also when none is chosen
    void file_of_version_12_keeps_its_monster() {
        const std::filesystem::path file = fresh_directory("upgrade-12") / "user-data.sqlite3";
        {
            common::sqlite_database database = common::sqlite_database::create_new(file);
            write_version(database, 12);
            database.execute("INSERT INTO CHOSEN_MONSTER (ID, NAME, RANK, CLOSE_COATING) VALUES (1, 'Tigrex', 1, 1)");
        }
        const user_data::hunted_monster kept = user_data::chosen_monster::open(file).load();
        CHECK(kept == user_data::hunted_monster("Tigrex", user_data::hunt_rank::low, true) && kept.has_attacks());
        const std::filesystem::path empty = fresh_directory("upgrade-12-empty") / "user-data.sqlite3";
        {
            common::sqlite_database database = common::sqlite_database::create_new(empty);
            write_version(database, 12);
        }
        CHECK(user_data::chosen_monster::open(empty).load() == user_data::hunted_monster());
    }

    // the monster of a version 10 file is hunted in G rank
    void file_of_version_10_keeps_its_monster() {
        const std::filesystem::path file = fresh_directory("upgrade-10") / "user-data.sqlite3";
        {
            common::sqlite_database database = common::sqlite_database::create_new(file);
            write_version(database, 10);
            database.execute("INSERT INTO CHOSEN_MONSTER (ID, NAME) VALUES (1, 'Rathian')");
        }
        CHECK(user_data::chosen_monster::open(file).load() == user_data::hunted_monster("Rathian", user_data::hunt_rank::g));
    }

    void ranks_of_weapons() {
        using user_data::hunt_rank;
        for (int rarity = 1; rarity <= 10; rarity++) {
            CHECK(user_data::rank_of_weapon(rarity) == (rarity <= 5 ? hunt_rank::low : rarity <= 8 ? hunt_rank::high : hunt_rank::g));
        }
    }

    // the Torso Inc set of two_sets with every kind of choice
    user_data::goal_content sample_goal() {
        using data_structures::step_kind;
        const user_data::named_choices choices(
            {
                user_data::named_row_way(user_data::cost_row_kind::piece, "Helm B", user_data::named_piece_way(step_kind::forge, 1)),
                user_data::named_row_way(user_data::cost_row_kind::decoration, "Attack Jewel", 2),
                user_data::named_row_way(user_data::cost_row_kind::weapon, "Wyvern's Bow", user_data::named_weapon_path({"Bow I", "Wyvern's Bow"}, 0, step_kind::draw)),
            },
            {{"Wyvern's Bow", data_structures::bowgun_state(3, {data_structures::bowgun_attachment::silencer})}});
        return {false, false, two_sets().at(1), "Wyvern's Bow", {"Guts", "Focus"}, choices};
    }

    void goal_round_trip_keeps_everything() {
        user_data::goal_records store = user_data::goal_records::open(fresh_directory("goal-round-trip") / "user-data.sqlite3");
        const int id = store.add_goal("2026-11-21T10:00:00Z", "Bow goal", sample_goal());
        const std::vector<user_data::goal_set> goals = store.load_goals();
        CHECK(goals.size() == 1);
        CHECK(goals.front().get_id() == id);
        CHECK(goals.front().get_saved_at() == "2026-11-21T10:00:00Z");
        CHECK(goals.front().get_name() == "Bow goal");
        CHECK(goals.front().get_content() == sample_goal());
        // no weapon and no choices come back as they went
        const user_data::goal_content bare(true, true, two_sets().at(0), "", {}, {});
        (void) store.add_goal("2026-11-21T11:00:00Z", "Bare", bare);
        CHECK(store.load_goals().front().get_content() == bare);
    }

    void goals_are_newest_first() {
        user_data::goal_records store = user_data::goal_records::open(fresh_directory("goals-order") / "user-data.sqlite3");
        const int first = store.add_goal("2026-11-21T10:00:00Z", "First", sample_goal());
        const int second = store.add_goal("2026-11-21T12:00:00Z", "Second", sample_goal());
        const int third = store.add_goal("2026-11-21T12:00:00Z", "Third", sample_goal());
        std::vector<int> order;
        for (const user_data::goal_set& goal : store.load_goals()) {
            order.push_back(goal.get_id());
        }
        CHECK(order == (std::vector<int>{third, second, first}));
    }

    void goal_edits_write_one_row() {
        using data_structures::step_kind;
        user_data::goal_records store = user_data::goal_records::open(fresh_directory("goal-edits") / "user-data.sqlite3");
        const int id = store.add_goal("2026-11-21T10:00:00Z", "Bow goal", sample_goal());
        const int other = store.add_goal("2026-11-21T09:00:00Z", "Other", sample_goal());
        store.rename_goal(id, "Renamed");
        store.set_goal_weapon(id, "");
        const user_data::named_row_way helm(user_data::cost_row_kind::piece, "Helm B", user_data::named_piece_way(step_kind::felyne, 0));
        const user_data::named_row_way mail(user_data::cost_row_kind::piece, "Mail B", user_data::named_piece_way(step_kind::ticket, 0));
        store.set_goal_way(id, helm);
        store.set_goal_way(id, mail);
        const data_structures::bowgun_state target(4, {});
        store.set_goal_bowgun_target(id, "Wyvern's Bow", target);
        const user_data::goal_content& before = sample_goal();
        const user_data::named_choices expected = before.get_choices().with_way(helm).with_way(mail).with_bowgun_target("Wyvern's Bow", target);
        const std::vector<user_data::goal_set> goals = store.load_goals();
        CHECK(goals.size() == 2);
        CHECK(goals.front().get_id() == id);
        CHECK(goals.front().get_name() == "Renamed");
        CHECK(goals.front().get_content().get_weapon_name().empty());
        CHECK(goals.front().get_content().get_choices() == expected);
        CHECK(goals.front().get_content().get_choices().get_ways().size() == 4);
        // the other goal keeps everything
        CHECK(goals.back().get_id() == other && goals.back().get_content() == sample_goal() && goals.back().get_name() == "Other");
    }

    void remove_goal_removes_its_rows() {
        const std::filesystem::path file = fresh_directory("goal-remove") / "user-data.sqlite3";
        user_data::goal_records store = user_data::goal_records::open(file);
        const int id = store.add_goal("2026-11-21T10:00:00Z", "Gone", sample_goal());
        const int kept = store.add_goal("2026-11-21T11:00:00Z", "Kept", sample_goal());
        store.remove_goal(id);
        for (const std::string table : {"GOALS WHERE ID", "GOAL_DECORATIONS WHERE GOAL_ID", "GOAL_THRESHOLDS WHERE GOAL_ID", "GOAL_WAYS WHERE GOAL_ID",
                                        "GOAL_WAY_CHAINS WHERE GOAL_ID", "GOAL_BOWGUN_TARGETS WHERE GOAL_ID"}) {
            CHECK(count_rows(file, "SELECT count(*) FROM " + table + " = ?", id) == 0);
            CHECK(count_rows(file, "SELECT count(*) FROM " + table + " = ?", kept) > 0);
        }
        CHECK(store.load_goals().size() == 1 && store.load_goals().front().get_content() == sample_goal());
    }

    void same_set_tells_plate_apart() {
        const user_data::goal_content goal = sample_goal();
        const user_data::saved_set& set = goal.get_set();
        const auto with_set = [&goal](const user_data::saved_set& other) {
            return user_data::goal_content(goal.is_blademaster(), goal.is_male(), other, goal.get_weapon_name(), goal.get_desired_thresholds(), goal.get_choices());
        };
        CHECK(goal.is_same_set(goal));
        // choices, desired skills, free slots, weapon slots and reached skills do not count
        const user_data::saved_set loose(set.get_pieces(), 0, set.get_equipped_decorations(), set.get_plate_decorations(), 3, 3, 3, 3, {});
        CHECK(goal.is_same_set(user_data::goal_content(false, false, loose, "wyvern's bow", {}, {})));
        CHECK(!goal.is_same_set(user_data::goal_content(false, true, set, goal.get_weapon_name(), {}, {})));
        CHECK(!goal.is_same_set(user_data::goal_content(true, false, set, goal.get_weapon_name(), {}, {})));
        CHECK(!goal.is_same_set(user_data::goal_content(false, false, set, "", {}, {})));
        std::array<std::string, 5> pieces = set.get_pieces();
        pieces.at(4) = "Greaves A";
        CHECK(!goal.is_same_set(with_set(user_data::saved_set(pieces, 3, set.get_equipped_decorations(), set.get_plate_decorations(), 0, 1, 0, 1, {}))));
        // the same Attack Jewels, one moved from the plate to another piece
        CHECK(!goal.is_same_set(with_set(user_data::saved_set(set.get_pieces(), 3, {{"Attack Jewel", 2}}, {{"Attack Jewel", 1}}, 0, 1, 0, 1, {}))));
        CHECK(!goal.is_same_set(with_set(user_data::saved_set(set.get_pieces(), 3, {{"Attack Jewel", 1}}, {{"Attack Jewel", 3}}, 0, 1, 0, 1, {}))));
    }

    // every field of an owned list as text, so two lists compare at once
    std::vector<std::string> owned_lines(const user_data::owned_list& owned) {
        std::vector<std::string> out;
        for (const user_data::owned_material& material : owned.get_materials()) {
            out.push_back("material " + material.get_name() + " " + std::to_string(material.get_count()));
        }
        for (const user_data::owned_decoration& decoration : owned.get_decorations()) {
            out.push_back("decoration " + decoration.get_name() + " " + std::to_string(decoration.get_in_box()) + " " + std::to_string(decoration.get_attached()));
        }
        for (const user_data::owned_armor& piece : owned.get_armor()) {
            out.push_back("armor " + std::to_string(piece.get_type()) + " " + piece.get_name() + " " + std::to_string(piece.get_level()));
        }
        for (const user_data::owned_weapon& weapon : owned.get_weapons()) {
            std::string line = "weapon " + std::to_string(weapon.is_ranged()) + " " + weapon.get_name();
            if (weapon.get_bowgun()) {
                line += " stage " + std::to_string(weapon.get_bowgun()->get_stage());
                for (const data_structures::bowgun_attachment attachment : weapon.get_bowgun()->get_attachments()) {
                    line += " " + std::to_string(std::to_underlying(attachment));
                }
            }
            out.push_back(line);
        }
        if (owned.get_money()) {
            out.push_back("money " + std::to_string(*owned.get_money()));
        }
        if (owned.get_progress()) {
            out.push_back("level " + std::to_string(owned.get_progress()->get_level()));
            for (const std::string& name : owned.get_progress()->get_obtained()) {
                out.push_back("obtained " + name);
            }
            for (const int bit : owned.get_progress()->get_cleared()) {
                out.push_back("cleared " + std::to_string(bit));
            }
        }
        return out;
    }

    user_data::owned_list sample_owned() {
        using data_structures::bowgun_attachment;
        return {{{"Iron Ore", 5}, {"Machalite Ore", 12}},
                {{"Attack Jewel", 2, 1}},
                {{2, "Bone Mail", 3}, {1, "Leather Helm", 0}},
                {{false, "Buster Sword", std::nullopt},
                 {true, "Shooter's Barrel", data_structures::bowgun_state(2, {bowgun_attachment::zoom_scope, bowgun_attachment::long_barrel, bowgun_attachment::shield})},
                 {true, "Valkyrie Fire", data_structures::bowgun_state()}},
                242842,
                search_logic::hunter_sex::female,
                user_data::hunter_progress({"Iron Ore", "Machalite Ore", "Rathalos Plate"}, 5, {0, 287, 503})};
    }

    void progress_is_kept_with_the_owned_list() {
        const std::filesystem::path file = fresh_directory("progress") / "user-data.sqlite3";
        user_data::owned_records store = user_data::owned_records::open(file);
        CHECK(!store.load_owned().get_progress().has_value());
        const user_data::save_source source("/saves/MHP2NDG.BIN", 1, "Papac", "2026-11-16T10:00:00Z");
        store.replace_owned(source, sample_owned());
        const std::optional<user_data::hunter_progress> kept = sample_owned().get_progress();
        CHECK(store.load_owned().get_progress() == kept);
        // the edits of the owned page leave it alone, a material that ran out too
        store.set_money(7);
        store.set_material("Iron Ore", 0);
        CHECK(store.load_owned().get_progress() == kept);
        // another reading replaces it, the undo brings it back
        const user_data::owned_list before = store.load_owned();
        const user_data::hunter_progress fresh({}, 0);
        store.replace_owned(source, user_data::owned_list({}, {}, {}, {}, 0, search_logic::hunter_sex::male, fresh));
        CHECK(store.load_owned().get_progress() == fresh);
        store.restore_owned(source, before);
        CHECK(store.load_owned().get_progress() == kept);
        store.restore_owned(std::nullopt, user_data::owned_list({}, {}, {}, {}));
        CHECK(!store.load_owned().get_progress().has_value());
        CHECK(count_rows(file, "SELECT COUNT(*) + 0 * ? FROM OWNED_OBTAINED", 0) == 0);
    }

    void owned_round_trip() {
        const std::filesystem::path file = fresh_directory("owned") / "user-data.sqlite3";
        user_data::owned_records store = user_data::owned_records::open(file);
        store.replace_owned(user_data::save_source("/saves/MHP2NDG.BIN", 1, "Papac", "2026-11-16T10:00:00Z"), sample_owned());
        CHECK(owned_lines(store.load_owned()) == owned_lines(sample_owned()));
        CHECK(store.load_owned().get_money() == 242842 && store.load_owned().get_sex() == search_logic::hunter_sex::female);
        // an edit of the list keeps the money and the sex of the reading
        store.set_material("Iron Ore", 6);
        CHECK(store.load_owned().get_money() == 242842 && store.load_owned().get_sex() == search_logic::hunter_sex::female);
        const std::optional<user_data::save_source> source = store.load_save_source();
        CHECK(source.has_value() && source->get_path() == "/saves/MHP2NDG.BIN" && source->get_hunter() == 1 && source->get_hunter_name() == "Papac" &&
              source->get_read_at() == "2026-11-16T10:00:00Z");
        // another hunter of the same save keeps the last reading, another save forgets it
        store.set_save_path("/saves/MHP2NDG.BIN", 2);
        const std::optional<user_data::save_source> same = store.load_save_source();
        CHECK(same.has_value() && same->get_hunter() == 2 && same->get_hunter_name() == "Papac" && same->get_read_at() == "2026-11-16T10:00:00Z");
        store.set_save_path("/other/MHP2NDG.BIN", 2);
        const std::optional<user_data::save_source> moved = store.load_save_source();
        CHECK(moved.has_value() && moved->get_path() == "/other/MHP2NDG.BIN" && moved->get_hunter() == 2 && moved->get_hunter_name().empty() &&
              moved->get_read_at().empty());
        // the weapon without a stage stays one without a bowgun state
        CHECK(count_rows(file, "SELECT COUNT(*) FROM OWNED_WEAPONS WHERE STAGE IS NULL AND RANGED = ?", 0) == 1);
    }

    void replace_owned_overwrites_edits() {
        const std::filesystem::path file = fresh_directory("owned-replace") / "user-data.sqlite3";
        user_data::owned_records store = user_data::owned_records::open(file);
        store.set_material("Dragonite Ore", 9);
        store.set_armor(3, "Rathalos Vambraces", 1);
        store.replace_owned(user_data::save_source("/saves/MHP2NDG.BIN", 0, "Tafec", "2026-11-16T10:00:00Z"), sample_owned());
        CHECK(owned_lines(store.load_owned()) == owned_lines(sample_owned()));
    }

    void restore_owned_without_source_forgets_it() {
        const std::filesystem::path file = fresh_directory("owned-restore") / "user-data.sqlite3";
        user_data::owned_records store = user_data::owned_records::open(file);
        store.replace_owned(user_data::save_source("/saves/MHP2NDG.BIN", 0, "Tafec", "2026-11-16T10:00:00Z"), sample_owned());
        store.restore_owned(std::nullopt, user_data::owned_list({}, {}, {}, {}));
        CHECK(!store.load_save_source().has_value());
        CHECK(owned_lines(store.load_owned()).empty());
        CHECK(!store.load_owned().get_money().has_value() && !store.load_owned().get_sex().has_value());
        CHECK(count_rows(file, "SELECT COUNT(*) + 0 * ? FROM OWNED_HUNTER", 0) == 0);
    }

    // typed money changes only the money, the sex and the save of the last reading stay
    void set_money_keeps_sex_and_source() {
        const std::filesystem::path file = fresh_directory("owned-money") / "user-data.sqlite3";
        user_data::owned_records store = user_data::owned_records::open(file);
        store.set_money(0);
        CHECK(store.load_owned().get_money() == 0 && !store.load_owned().get_sex().has_value());
        store.replace_owned(user_data::save_source("/saves/MHP2NDG.BIN", 1, "Papac", "2026-11-16T10:00:00Z"),
                            user_data::owned_list({}, {}, {}, {}, 242842, search_logic::hunter_sex::male));
        store.set_money(5000);
        CHECK(store.load_owned().get_money() == 5000 && store.load_owned().get_sex() == search_logic::hunter_sex::male);
        const std::optional<user_data::save_source> source = store.load_save_source();
        CHECK(source.has_value() && source->get_hunter_name() == "Papac" && source->get_read_at() == "2026-11-16T10:00:00Z");
    }

    void owned_edits_are_written_at_once() {
        using data_structures::bowgun_attachment;
        const std::filesystem::path file = fresh_directory("owned-edits") / "user-data.sqlite3";
        user_data::owned_records first = user_data::owned_records::open(file);
        first.replace_owned(user_data::save_source("/saves/MHP2NDG.BIN", 0, "Tafec", "2026-11-16T10:00:00Z"), sample_owned());
        first.set_armor(2, "Bone Mail", 4);
        first.set_armor(1, "Leather Helm", std::nullopt);
        first.set_material("Iron Ore", 0);
        first.set_material("Earth Crystal", 3);
        first.set_decoration("Attack Jewel", 0, 0);
        first.set_weapon(false, "Buster Sword", std::nullopt);
        first.set_weapon(true, "Valkyrie Fire", std::optional<data_structures::bowgun_state>(data_structures::bowgun_state(1, {bowgun_attachment::silencer})));
        first.set_weapon(false, "Iron Katana", std::optional<data_structures::bowgun_state>());
        const user_data::owned_records second = user_data::owned_records::open(file);
        CHECK(owned_lines(second.load_owned()) ==
              (std::vector<std::string>{"material Earth Crystal 3", "material Machalite Ore 12", "armor 2 Bone Mail 4", "weapon 0 Iron Katana",
                                        "weapon 1 Shooter's Barrel stage 2 1 3 4", "weapon 1 Valkyrie Fire stage 1 0", "money 242842",
                                                                        "level 5", "obtained Iron Ore", "obtained Machalite Ore", "obtained Rathalos Plate", "cleared 0", "cleared 287", "cleared 503"}));
    }

    // the window shows only the best sets while a weak cut finds them by the billion
    void live_results_keeps_only_the_best() {
        user_data::live_results live(1000000);
        const auto rest = std::make_shared<data_structures::armor_piece>(1, 2, "rest", 0, 0, 0, 0, 0, 0, 0, std::map<int, int>());
        for (int defence = 1; defence <= 10000; defence++) {
            const auto helmet = std::make_shared<data_structures::armor_piece>(1000 + defence, 1, "helmet", defence, 0, 0, 0, 0, 0, 0, std::map<int, int>());
            live.found(data_structures::armor_set(helmet, rest, rest, rest, rest, 0, 99), "");
        }
        const std::vector<data_structures::armor_set> best = live.snapshot();
        CHECK(best.size() == 200);
        if (best.size() == 200) {
            CHECK(best.front().get_final_defence() == 10000 && best.back().get_final_defence() == 9801);
        }
        CHECK(std::ranges::is_sorted(best, std::ranges::greater(), &data_structures::armor_set::get_final_defence));
        // fewer wanted solutions keep fewer
        user_data::live_results few(3);
        for (int defence = 1; defence <= 10; defence++) {
            const auto helmet = std::make_shared<data_structures::armor_piece>(2000 + defence, 1, "helmet", defence, 0, 0, 0, 0, 0, 0, std::map<int, int>());
            few.found(data_structures::armor_set(helmet, rest, rest, rest, rest, 0, 99), "");
        }
        CHECK(few.snapshot().size() == 3 && few.snapshot().front().get_final_defence() == 10);
    }

    void live_results_reports_progress_and_stop() {
        user_data::live_results live(100);
        CHECK((live.progress() == std::pair<std::size_t, std::size_t>(0, 0)));
        live.unit_done(3, 7);
        CHECK((live.progress() == std::pair<std::size_t, std::size_t>(3, 7)));
        CHECK(!live.should_stop());
        live.request_stop();
        CHECK(live.should_stop());
    }

    void listeners_share_the_stop() {
        user_data::live_results live(10);
        user_data::extra_progress extra;
        for (user_data::stoppable_listener* listener : std::array<user_data::stoppable_listener*, 2>{&live, &extra}) {
            CHECK(!listener->should_stop());
            CHECK(listener->branch_count_told() == 0);
            listener->many_branches(5);
            CHECK(listener->branch_count_told() == 5);
            listener->request_stop();
            CHECK(listener->should_stop());
        }
    }

    void material_names_come_from_recipes() {
        const data_structures::recipe_book recipes({{1, "Iron Ore"}, {2, "Moon Stone"}, {3, "Bone"}}, {{10, {{3, 1}}}}, {{20, {{1}}}});
        CHECK(recipes.material_names() == std::vector<std::string>({"Bone", "Iron Ore"}));
    }

    const std::vector<std::string> reference_thresholds = {"Guts", "Abnormal Sts Atk Up", "Focus", "Bullet Limit"};

    // the window runs the search the way setsmith-search does, so it finds the same sets in the same order
    void run_search_matches_the_command_line(const std::filesystem::path& file) {
        const user_data::loaded_game game = user_data::loaded_game::load(file);
        const user_data::search_conditions conditions(reference_thresholds, false, true, 3, "", data_structures::exclusions(), 1000, 100);
        user_data::live_results live(100);
        const search_logic::search_result result = user_data::run_search(conditions, game, live);
        search_logic::console_listener listener(std::cout);
        const search_logic::search_result expected = search_logic::search::find_solutions(
            search_logic::apply_exclusions(game.get_data(), game.get_recipes(), data_structures::exclusions()),
            search_logic::search_request(search_logic::threshold_group::all_of(reference_thresholds), search_logic::hunter_class::gunner, search_logic::hunter_sex::male)
                .with_weapon_decoration_slots(3),
            0, listener);
        CHECK(result.is_complete());
        CHECK(result.get_sets().size() == 100 && expected.get_sets().size() == 100);
        int same = 0;
        for (size_t index = 0; index < result.get_sets().size() && index < expected.get_sets().size(); index++) {
            same += result.get_sets().at(index).to_string(game.get_decoration_lookup()) == expected.get_sets().at(index).to_string(game.get_decoration_lookup()) ? 1 : 0;
        }
        CHECK(same == 100);
        CHECK(live.progress().first == live.progress().second && live.progress().second > 0);
    }

    // every helmet of rarity 1 a male blademaster can wear is left out, setsmith-search prints "nothing to search" for these
    user_data::search_conditions nothing_to_search() {
        return {{"Guts"}, true, true, 0, "", data_structures::exclusions({"Chain Helm", "Hunter's Cap", "Hunter's Helm", "Leather Helm", "Mafumofu Hood"}, {}, {}, 1, 1),
                1000, 100};
    }

    void nothing_to_search_is_complete(const std::filesystem::path& file) {
        const user_data::loaded_game game = user_data::loaded_game::load(file);
        user_data::live_results live(100);
        const search_logic::search_result result = user_data::run_search(nothing_to_search(), game, live);
        CHECK(result.get_sets().empty());
        CHECK(result.is_complete());
    }

    std::vector<std::string> sorted_unique(std::vector<std::string> names) {
        std::ranges::sort(names);
        names.erase(std::unique(names.begin(), names.end()), names.end());
        return names;
    }

    // three thresholds of one skill and one of another, the way the form sees them
    std::vector<data_structures::skill_threshold> made_up_levels() {
        return {{1, 10, "Attack Up (Small)", 10}, {1, 11, "Attack Up (Medium)", 15}, {1, 12, "Attack Up (Large)", 20}, {2, 20, "Guts", 10}};
    }

    void threshold_choice_keeps_the_highest() {
        const std::vector<data_structures::skill_threshold> levels = made_up_levels();
        CHECK(user_data::highest_per_skill({"Attack Up (Small)", "Guts", "Attack Up (Large)"}, levels) == std::vector<std::string>({"Guts", "Attack Up (Large)"}));
        CHECK(user_data::highest_per_skill({"Attack Up (Large)", "Attack Up (Small)"}, levels) == std::vector<std::string>({"Attack Up (Large)"}));
        CHECK(user_data::highest_per_skill({"Foo", "Attack Up (Small)", "Attack Up (Medium)"}, levels) == std::vector<std::string>({"Foo", "Attack Up (Medium)"}));
    }

    void enabled_part_drops_what_is_off() {
        const search_logic::threshold_group part = user_data::enabled_part(sample_tree());
        CHECK(part.get_thresholds() == std::vector<std::string>({"Guts"}));
        CHECK(part.get_groups().size() == 1);
        if (part.get_groups().size() == 1) {
            CHECK(part.get_groups().at(0).get_thresholds() == std::vector<std::string>({"Focus"}));
            CHECK(part.get_groups().at(0).get_at_least() == std::optional<std::size_t>(1));
        }
        CHECK(!part.get_at_least().has_value());
        CHECK(user_data::leaf_names(sample_tree()) == std::vector<std::string>({"Guts", "Focus", "Earplug", "Evasion +1"}));
        CHECK(user_data::wanted_names(sample_tree()) == std::vector<std::string>({"Guts", "Focus"}));
    }

    void invalid_groups_skip_disabled_parts() {
        // empty, 2 of 2 with one off, and a disabled group holding an empty one
        const user_data::condition_group tree("", std::nullopt, true, {},
                                              {{"", std::nullopt, true, {}, {}},
                                               {"", 2, true, {{"Guts"}, {"Focus", false}}, {}},
                                               {"", std::nullopt, false, {}, {{"", std::nullopt, true, {}, {}}}}});
        CHECK(user_data::invalid_groups(tree) == std::vector<user_data::group_path>({{0}, {1}}));
        CHECK(user_data::invalid_groups(sample_tree()).empty());
        // the top is never invalid, an empty one only has nothing to search
        CHECK(user_data::invalid_groups(user_data::condition_group::all_of({})).empty());
    }

    void condition_text_names_groups() {
        CHECK(user_data::condition_text(sample_tree()) == "Guts, Sharp");
        const user_data::condition_group plain("", std::nullopt, true, {{"Attack Up (Medium)"}},
                                               {{"", 1, true, {{"Sharpness +1"}, {"Sharp Sword"}}, {}}, {"", std::nullopt, true, {{"Earplug"}, {"Guts"}}, {}}});
        CHECK(user_data::condition_text(plain) == "Attack Up (Medium), 1 of (Sharpness +1, Sharp Sword), (Earplug, Guts)");
        CHECK(user_data::condition_text(user_data::condition_group::all_of({"Guts", "Focus"})) == "Guts, Focus");
    }

    void highest_holds_within_one_group() {
        const std::vector<data_structures::skill_threshold> levels = made_up_levels();
        const user_data::condition_group both = user_data::condition_group::all_of({"Attack Up (Small)", "Attack Up (Medium)"});
        CHECK(user_data::highest_in_each_group(both, levels) == user_data::condition_group::all_of({"Attack Up (Medium)"}));
        const user_data::condition_group apart("", std::nullopt, true, {{"Attack Up (Medium)"}}, {{"", std::nullopt, true, {{"Attack Up (Small)"}}, {}}});
        CHECK(user_data::highest_in_each_group(apart, levels) == apart);
        const user_data::condition_group off("", std::nullopt, true, {{"Attack Up (Medium)", false}, {"Attack Up (Small)"}}, {});
        CHECK(user_data::highest_in_each_group(off, levels) == off);
    }

    void edits_follow_the_path() {
        using user_data::condition_group;
        const condition_group tree = sample_tree();
        CHECK(user_data::group_at(tree, {0}).get_name() == "Sharp");
        CHECK(user_data::with_leaf(tree, {0}, "Guard +1", true) ==
              condition_group("", std::nullopt, true, {{"Guts"}},
                              {{"Sharp", 1, true, {{"Focus"}, {"Earplug", false}, {"Guard +1"}}, {}}, {"", std::nullopt, false, {{"Evasion +1"}}, {}}}));
        CHECK(user_data::with_leaf(tree, {}, "Guts", false) ==
              condition_group("", std::nullopt, true, {}, {{"Sharp", 1, true, {{"Focus"}, {"Earplug", false}}, {}}, {"", std::nullopt, false, {{"Evasion +1"}}, {}}}));
        CHECK(user_data::with_leaf_enabled(tree, {0}, 1, true) ==
              condition_group("", std::nullopt, true, {{"Guts"}}, {{"Sharp", 1, true, {{"Focus"}, {"Earplug"}}, {}}, {"", std::nullopt, false, {{"Evasion +1"}}, {}}}));
        CHECK(user_data::with_group_added(tree, {0}) ==
              condition_group("", std::nullopt, true, {{"Guts"}},
                              {{"Sharp", 1, true, {{"Focus"}, {"Earplug", false}}, {{"", std::nullopt, true, {}, {}}}}, {"", std::nullopt, false, {{"Evasion +1"}}, {}}}));
        CHECK(user_data::without_group(tree, {0}) == condition_group("", std::nullopt, true, {{"Guts"}}, {{"", std::nullopt, false, {{"Evasion +1"}}, {}}}));
        CHECK(user_data::with_group_enabled(tree, {1}, true) ==
              condition_group("", std::nullopt, true, {{"Guts"}}, {{"Sharp", 1, true, {{"Focus"}, {"Earplug", false}}, {}}, {"", std::nullopt, true, {{"Evasion +1"}}, {}}}));
        CHECK(user_data::with_at_least(tree, {0}, std::nullopt) ==
              condition_group("", std::nullopt, true, {{"Guts"}},
                              {{"Sharp", std::nullopt, true, {{"Focus"}, {"Earplug", false}}, {}}, {"", std::nullopt, false, {{"Evasion +1"}}, {}}}));
        CHECK(user_data::with_name(tree, {0}, "Edge") ==
              condition_group("", std::nullopt, true, {{"Guts"}}, {{"Edge", 1, true, {{"Focus"}, {"Earplug", false}}, {}}, {"", std::nullopt, false, {{"Evasion +1"}}, {}}}));
        CHECK(user_data::without_leaves_named(tree, {"Focus", "Evasion +1"}) ==
              condition_group("", std::nullopt, true, {{"Guts"}}, {{"Sharp", 1, true, {{"Earplug", false}}, {}}, {"", std::nullopt, false, {}, {}}}));
    }

    void edits_refuse_the_root() {
        const user_data::condition_group tree = sample_tree();
        CHECK(throws([&] { (void) user_data::without_group(tree, {}); }));
        CHECK(throws([&] { (void) user_data::with_group_enabled(tree, {}, false); }));
        CHECK(throws([&] { (void) user_data::with_at_least(tree, {}, 1); }));
        CHECK(throws([&] { (void) user_data::with_name(tree, {}, "Top"); }));
    }

    void edits_refuse_a_missing_path() {
        const user_data::condition_group tree = sample_tree();
        CHECK(throws([&] { (void) user_data::group_at(tree, {5}); }));
        CHECK(throws([&] { (void) user_data::with_leaf(tree, {0, 3}, "Guts", true); }));
        CHECK(throws([&] { (void) user_data::with_leaf_enabled(tree, {0}, 7, true); }));
    }

    void with_leaf_keeps_one_name() {
        const user_data::condition_group once = user_data::with_leaf(user_data::condition_group::all_of({}), {}, "Guts", true);
        CHECK(user_data::with_leaf(once, {}, "Guts", true) == user_data::condition_group::all_of({"Guts"}));
    }

    void threshold_choice_blocks_the_lower() {
        const std::vector<data_structures::skill_threshold> levels = made_up_levels();
        CHECK(user_data::blocked_by({"Attack Up (Medium)"}, levels) == std::vector<std::string>({"Attack Up (Small)"}));
        CHECK(user_data::blocked_by({"Attack Up (Large)"}, levels) == std::vector<std::string>({"Attack Up (Small)", "Attack Up (Medium)"}));
        CHECK(user_data::blocked_by({"guts"}, levels).empty());
        CHECK(user_data::blocked_by({}, levels).empty());
    }

    // A1 and A2 share a skill, B and C have their own
    user_data::combination_book made_up_book() {
        user_data::combination_book book({{1, 1, "A1", 10}, {1, 2, "A2", 15}, {2, 3, "B", 10}, {3, 4, "C", 10}});
        book.record({"A1"}, true);
        book.record({"A2"}, false);
        book.record({"B"}, true);
        book.record({"C"}, true);
        return book;
    }

    using combinations = std::vector<std::vector<std::string>>;

    void book_needs_a_finished_first_round() {
        user_data::combination_book book = made_up_book();
        CHECK(!book.can_extend());
        book.finish_first_round();
        CHECK(book.can_extend());
        CHECK(user_data::canonical({"b", "A", "a"}) == std::vector<std::string>({"A", "a", "b"}));
    }

    void book_counts_the_levels() {
        CHECK((made_up_book().levels() == std::map<std::string, int>{{"A1", 1}, {"A2", 2}, {"B", 1}, {"C", 1}}));
        // the order of the candidates does not matter
        CHECK((user_data::combination_book({{1, 3, "A3", 20}, {1, 1, "A1", 10}, {1, 2, "A2", 15}}).levels() == std::map<std::string, int>{{"A1", 1}, {"A2", 2}, {"A3", 3}}));
    }

    void book_pairs_only_reachable_singles_of_other_skills() {
        user_data::combination_book book = made_up_book();
        book.finish_first_round();
        CHECK(book.next_round({"B"}) == combinations({{"A1", "B"}, {"B", "C"}}));
        CHECK(book.next_round({"A1"}) == combinations({{"A1", "B"}, {"A1", "C"}}));
        // a reachable A2 is still the skill of A1
        book.record({"A2"}, true);
        CHECK(book.next_round({"A1"}) == combinations({{"A1", "B"}, {"A1", "C"}}));
    }

    void book_skips_what_is_known() {
        user_data::combination_book book = made_up_book();
        book.finish_first_round();
        book.record({"C", "B"}, false);
        CHECK(book.next_round({"B"}) == combinations({{"A1", "B"}}));
        book.record({"A1", "B"}, true);
        CHECK(book.next_round({"B"}).empty());
        CHECK(book.next_round({"A1", "B"}).empty());
    }

    // the short answer is the long one without its list, whatever is known
    void book_tells_whether_a_round_is_left() {
        user_data::combination_book book = made_up_book();
        book.finish_first_round();
        const auto agrees = [&book] {
            for (const std::vector<std::string>& row : combinations({{"A1"}, {"B"}, {"C"}, {"A1", "B"}, {"A1", "C"}, {"B", "C"}, {"A1", "B", "C"}})) {
                CHECK(book.has_next_round(row) == !book.next_round(row).empty());
            }
        };
        agrees();
        CHECK(book.has_next_round({"B"}));
        book.record({"C", "B"}, false);
        agrees();
        CHECK(book.has_next_round({"B"}));
        book.record({"A1", "B"}, true);
        agrees();
        // A1 with C is left, the triple has the unreachable pair
        CHECK(!book.has_next_round({"B"}) && book.has_next_round({"A1"}) && !book.has_next_round({"A1", "B"}));
        book.record({"A1", "C"}, true);
        agrees();
        CHECK(!book.has_next_round({"A1"}));
    }

    // +1 of one row leaves the button for all with the largest size that has something left
    void book_for_all_follows_a_row_round() {
        user_data::combination_book book = made_up_book();
        book.finish_first_round();
        book.record({"A1", "B"}, true);
        book.record({"A1", "C"}, false);
        CHECK(book.next_round_for_all() == combinations({{"B", "C"}}));
        book.remember_round_for_all();
        CHECK(book.next_round_for_all() == combinations({{"B", "C"}}));
        book.record({"B", "C"}, true);
        CHECK(book.next_round_for_all().empty());
    }

    void book_for_all_uses_the_largest_and_no_twins() {
        user_data::combination_book book = made_up_book();
        book.finish_first_round();
        CHECK(book.next_round_for_all() == combinations({{"A1", "B"}, {"A1", "C"}, {"B", "C"}}));
        book.record({"A1", "B"}, true);
        book.record({"A1", "C"}, true);
        book.record({"B", "C"}, true);
        CHECK(book.next_round_for_all() == combinations({{"A1", "B", "C"}}));
    }

    // a stopped round for all goes on with its pairs before any triple
    void book_for_all_finishes_a_stopped_round() {
        user_data::combination_book book = made_up_book();
        book.finish_first_round();
        book.remember_round_for_all();
        book.record({"A1", "B"}, true);
        CHECK(book.next_round_for_all() == combinations({{"A1", "C"}, {"B", "C"}}));
        book.record({"A1", "C"}, false);
        CHECK(book.next_round_for_all() == combinations({{"B", "C"}}));
        book.record({"B", "C"}, true);
        CHECK(book.next_round_for_all().empty());
    }

    // the set of the sketch, the expected values computed apart from this code over the database of 2026-11-19
    // the set of the sketch as set_cost_of_the_sketch builds it
    std::optional<data_structures::armor_set> sketch_set_of(const user_data::loaded_game& game) {
        const user_data::search_conditions conditions(std::vector<std::string>{}, true, true, 0, "", data_structures::exclusions(), 1000, 100);
        const user_data::saved_set saved({"Fatalis Head Z", "Fatalis Hide Z", "Fatalis Claw Z", "Fatalis Spine Z", "Fatalis Feet Z"}, 0, {{"Fierce Jewel", 5}}, {}, 0, 0, 0,
                                         0, {});
        const user_data::resolved_search resolved =
            user_data::resolve(user_data::saved_search(1, "2026-11-19T12:00:00Z", "Sketch", conditions, {saved}), game.get_data(), game.get_recipes(), game.get_weapons());
        return resolved.get_sets().size() == 1 ? resolved.get_sets().front() : std::nullopt;
    }

    void goal_of_the_sketch_round_trip(const std::filesystem::path& file) {
        const user_data::loaded_game game = user_data::loaded_game::load(file);
        const std::optional<data_structures::armor_set> set = sketch_set_of(game);
        const std::optional<data_structures::weapon> knockout = game.get_weapons().find("Knockout Dragonsword");
        const std::optional<data_structures::weapon> bone = game.get_weapons().find("Bone Blade");
        CHECK(set.has_value() && knockout.has_value() && bone.has_value());
        if (!set || !knockout || !bone) {
            return;
        }
        const std::optional<user_data::weapon_path> path = user_data::path_from(game.get_weapons(), knockout->get_id(), bone->get_id(), data_structures::step_kind::forge);
        CHECK(path.has_value());
        const user_data::cost_choices choices = user_data::cost_choices().with_way(user_data::cost_row_kind::weapon, knockout->get_id(), *path);
        const user_data::goal_content content = user_data::goal_content_of(*set, true, true, "Knockout Dragonsword", {"Attack Up (Large)"}, choices, game.get_data(),
                                                                           game.get_decoration_costs(), game.get_weapons());
        CHECK(content.get_set().get_pieces().at(0) == "Fatalis Head Z" && content.get_desired_thresholds() == std::vector<std::string>{"Attack Up (Large)"});
        user_data::goal_records store = user_data::goal_records::open(fresh_directory("goal-sketch") / "user-data.sqlite3");
        (void) store.add_goal("2026-11-21T10:00:00Z", "Sketch", content);
        const user_data::resolved_goal resolved =
            user_data::resolve_goal(store.load_goals().front(), game.get_data(), game.get_weapons(), game.get_decoration_costs());
        CHECK(resolved.get_missing().empty() && resolved.get_set().has_value() && resolved.get_weapon_id() == knockout->get_id());
        if (!resolved.get_set()) {
            return;
        }
        const user_data::set_cost cost = user_data::cost_of_set(*resolved.get_set(), resolved.get_weapon_id(), user_data::owned_list({}, {}, {}, {}),
                                                                resolved.get_choices(), game.get_armor_costs(false), game.get_weapons(), game.get_decoration_costs()).value();
        CHECK(cost.get_weapon_price() == 289700);
        const user_data::cost_row& weapon = cost.get_rows().back();
        CHECK(weapon.get_chosen() && way_label(game.get_weapons(), weapon.get_options().at(*weapon.get_chosen()).get_way()) == "from Bone Blade, forge, 8 steps");
    }

    void resolve_goal_reports_a_missing_weapon(const std::filesystem::path& file) {
        const user_data::loaded_game game = user_data::loaded_game::load(file);
        const user_data::saved_set saved({"Fatalis Head Z", "Fatalis Hide Z", "Fatalis Claw Z", "Fatalis Spine Z", "Fatalis Feet Z"}, 0, {{"Fierce Jewel", 5}}, {}, 0, 0, 0,
                                         0, {});
        const user_data::goal_set missing(1, "2026-11-21T10:00:00Z", "Gone", user_data::goal_content(true, true, saved, "No Such Blade", {}, {}));
        const user_data::resolved_goal resolved = user_data::resolve_goal(missing, game.get_data(), game.get_weapons(), game.get_decoration_costs());
        CHECK(!resolved.get_set().has_value());
        CHECK(std::ranges::contains(resolved.get_missing(), user_data::missing_name("weapon", "No Such Blade")));
        // without a weapon the set is built and has no weapon
        const user_data::goal_set bare(2, "2026-11-21T10:00:00Z", "Bare", user_data::goal_content(true, true, saved, "", {}, {}));
        const user_data::resolved_goal built = user_data::resolve_goal(bare, game.get_data(), game.get_weapons(), game.get_decoration_costs());
        CHECK(built.get_set().has_value() && !built.get_weapon_id().has_value() && built.get_missing().empty());
    }

    // the names of the key materials in each row of the cost of the sketch set
    std::map<std::string, std::vector<std::string>> keys_by_row(const user_data::loaded_game& game, const user_data::cost_choices& choices) {
        const user_data::owned_list owned({}, {}, {user_data::owned_armor(1, "Fatalis Head Z", 0)}, {});
        const user_data::set_cost cost = user_data::cost_of_set(sketch_set_of(game).value(), game.get_weapons().find("Knockout Dragonsword")->get_id(), owned, choices,
                                                                game.get_armor_costs(false), game.get_weapons(), game.get_decoration_costs()).value();
        std::map<std::string, std::vector<std::string>> out;
        for (const user_data::cost_row& row : cost.get_rows()) {
            for (const int item : user_data::key_items_of(row, game.get_smithy(), game.get_weapons())) {
                out[row.get_name()].push_back(game.item_name(item).value());
            }
        }
        return out;
    }

    void key_items_of_the_sketch(const std::filesystem::path& file) {
        const user_data::loaded_game game = user_data::loaded_game::load(file);
        const int knockout = game.get_weapons().find("Knockout Dragonsword")->get_id();
        const auto from = [&](const std::string& start, const data_structures::step_kind kind) {
            return user_data::cost_choices().with_way(user_data::cost_row_kind::weapon, knockout,
                                                      user_data::path_from(game.get_weapons(), knockout, game.get_weapons().find(start)->get_id(), kind).value());
        };
        const std::map<std::string, std::vector<std::string>> bone = keys_by_row(game, from("Bone Blade", data_structures::step_kind::forge));
        CHECK(bone.at("Fatalis Hide Z") == std::vector<std::string>{"HrdFatlisCrmHorn"});
        CHECK(bone.at("Fierce Jewel") == std::vector<std::string>{"Akito Jewel"});
        // nothing to forge, and a recipe that is always there has no key
        CHECK(!bone.contains("Fatalis Head Z") && !bone.contains("Knockout Dragonsword"));
    }

    void obtained_items_need_a_progress(const std::filesystem::path& file) {
        const user_data::loaded_game game = user_data::loaded_game::load(file);
        CHECK(!user_data::obtained_items(game, user_data::owned_list({{"Iron Ore", 3}}, {}, {}, {})).has_value());
        const user_data::owned_list owned({{"Iron Ore", 3}, {"Machalite Ore", 0}}, {}, {}, {}, 0, search_logic::hunter_sex::male,
                                          user_data::hunter_progress({"Sm Monster Bone", "No Such Item"}, 2));
        std::set<std::string> names;
        for (const int item : user_data::obtained_items(game, owned).value()) {
            names.insert(game.item_name(item).value());
        }
        CHECK(names == std::set<std::string>({"Iron Ore", "Sm Monster Bone"}));
    }

    void set_cost_of_the_sketch(const std::filesystem::path& file) {
        const user_data::loaded_game game = user_data::loaded_game::load(file);
        const user_data::search_conditions conditions(std::vector<std::string>{}, true, true, 0, "", data_structures::exclusions(), 1000, 100);
        const user_data::saved_set saved({"Fatalis Head Z", "Fatalis Hide Z", "Fatalis Claw Z", "Fatalis Spine Z", "Fatalis Feet Z"}, 0, {{"Fierce Jewel", 5}}, {}, 0, 0, 0,
                                         0, {});
        const user_data::resolved_search resolved =
            user_data::resolve(user_data::saved_search(1, "2026-11-19T12:00:00Z", "Sketch", conditions, {saved}), game.get_data(), game.get_recipes(), game.get_weapons());
        CHECK(resolved.get_missing().empty() && resolved.get_sets().size() == 1 && resolved.get_sets().at(0).has_value());
        const std::optional<data_structures::weapon> knockout = game.get_weapons().find("Knockout Dragonsword");
        CHECK(knockout.has_value());
        if (!resolved.get_missing().empty() || resolved.get_sets().size() != 1 || !resolved.get_sets().at(0) || !knockout) {
            return;
        }
        const data_structures::armor_set& set = *resolved.get_sets().at(0);
        const user_data::owned_list owned({}, {{"Fierce Jewel", 2, 0}}, {user_data::owned_armor(1, "Fatalis Head Z", 0)}, {});
        const user_data::set_cost cost =
            user_data::cost_of_set(set, knockout->get_id(), owned, {}, game.get_armor_costs(false), game.get_weapons(), game.get_decoration_costs()).value();
        CHECK(cost.get_pieces_price() == 222220);
        CHECK(cost.get_weapon_price() == 281350);
        const user_data::cost_row& weapon = cost.get_rows().back();
        CHECK(weapon.get_chosen() && way_label(game.get_weapons(), weapon.get_options().at(*weapon.get_chosen()).get_way()) == "from Fire Dragonsword, forge, 3 steps");
        CHECK(cost.get_upgrade_price() == 347715);
        CHECK(cost.get_defence_before() == 515 && cost.get_defence_after() == 575);
        const auto fierce = std::ranges::find(cost.get_rows(), std::string("Fierce Jewel"), &user_data::cost_row::get_name);
        CHECK(fierce != cost.get_rows().end() && fierce->get_have() == 2 && fierce->get_need() == 5 && fierce->get_price() == 3 * 375);
        CHECK(!cost.has_unknown(user_data::cost_row_kind::piece) && !cost.has_unknown(user_data::cost_row_kind::decoration));
        const user_data::set_cost nothing_owned =
            user_data::cost_of_set(set, knockout->get_id(), user_data::owned_list({}, {}, {}, {}), {}, game.get_armor_costs(false), game.get_weapons(),
                                   game.get_decoration_costs()).value();
        CHECK(nothing_owned.get_pieces_price() == 277775);
    }

    void skill_groups_keep_their_order() {
        std::vector<std::string> names;
        for (const user_data::skill_group& group : user_data::skill_groups()) {
            names.push_back(group.get_name());
        }
        CHECK(names == std::vector<std::string>({"Attack", "Survival", "Resistances", "Blademaster", "Bowgun", "Bow", "Gathering", "Items", "Other"}));
    }

    // made-up names, the skill numbers are real: 35 Attack, 22 Attack Bowgun Bow, 52 Gathering, 1 in no group
    void thresholds_fall_into_their_groups() {
        const std::vector<data_structures::skill_threshold> thresholds = {{35, 1, "Alpha +2", 20}, {22, 2, "Beta", 10}, {35, 3, "Alpha +1", 10}, {1, 4, "Gamma", 10}, {52, 5, "Delta", 10}};
        const std::vector<user_data::name_group> expected = {{"Attack", {"Alpha +1", "Alpha +2", "Beta"}}, {"Bowgun", {"Beta"}}, {"Bow", {"Beta"}}, {"Gathering", {"Delta"}}};
        CHECK(user_data::threshold_groups(thresholds) == expected);
        CHECK(user_data::form_choices(thresholds, {}, {}, {}, {}, {}).get_name_groups() == expected);
        CHECK(user_data::form_choices({}, {}, {}, {}, {}, {}).get_name_groups().empty());
    }

    void skill_groups_cover_the_game(const std::filesystem::path& file) {
        const user_data::loaded_game game = user_data::loaded_game::load(file);
        const user_data::form_choices choices = user_data::choices_of(game);
        std::set<int> in_game;
        for (const data_structures::skill_threshold& threshold : choices.get_threshold_levels()) {
            in_game.insert(threshold.get_skill_id());
        }
        std::set<int> grouped;
        for (const user_data::skill_group& group : user_data::skill_groups()) {
            grouped.insert(group.get_skill_ids().begin(), group.get_skill_ids().end());
        }
        CHECK(grouped == in_game);
        CHECK(choices.get_name_groups().size() == 9);
    }

    void choices_cover_the_game(const std::filesystem::path& file) {
        const user_data::loaded_game game = user_data::loaded_game::load(file);
        const user_data::form_choices choices = user_data::choices_of(game);
        std::vector<std::string> pieces;
        for (const data_structures::armor_piece_record& record : game.get_data().get_armor_pieces()) {
            pieces.push_back(record.get_piece()->get_name());
        }
        std::vector<std::string> decorations;
        for (const data_structures::decoration& decoration : game.get_data().get_decorations()) {
            decorations.push_back(decoration.get_name());
        }
        CHECK(choices.get_thresholds() == sorted_unique(game.get_data().positive_thresholds_except({})));
        CHECK(choices.get_threshold_levels().size() == choices.get_thresholds().size());
        CHECK(choices.get_pieces() == sorted_unique(pieces));
        CHECK(choices.get_decorations() == sorted_unique(decorations));
        CHECK(choices.get_materials() == game.get_recipes().material_names() && !choices.get_materials().empty());
        CHECK(choices.get_weapons().size() == game.get_weapons().get_weapons().size());
        CHECK(std::ranges::is_sorted(choices.get_weapons(), {}, &data_structures::weapon::get_name));
        CHECK(choices.get_thresholds().size() > 100 && choices.get_pieces().size() > 1000);
        CHECK(std::ranges::find(choices.get_thresholds(), std::string("Guts")) != choices.get_thresholds().end());
    }

    // skill 1 is Torso Inc, as in the searcher's tests
    std::map<int, data_structures::skill_with_thresholds> card_skills() {
        std::map<int, data_structures::skill_with_thresholds> skills;
        skills.emplace(1, data_structures::skill_with_thresholds(1, data_structures::skill_names::TORSO_INC));
        skills.emplace(2, data_structures::skill_with_thresholds(2, "Guts", {{2, 20, "Guts", 10}}));
        skills.emplace(3, data_structures::skill_with_thresholds(3, "Attack", {{3, 30, "Attack Up (Small)", 10}}));
        skills.emplace(4, data_structures::skill_with_thresholds(4, "Luck", {{4, 40, "Bad Luck", -10}}));
        return skills;
    }

    std::shared_ptr<const data_structures::armor_piece> card_piece(const int id, const int type_id, const int slots, std::map<int, int> skills) {
        return std::make_shared<data_structures::armor_piece>(id, type_id, "piece " + std::to_string(id), 10, 0, 0, 0, 0, 0, slots, std::move(skills));
    }

    // every jewel in a container of the set, none over its slots, the plate's own jewels only in the plate under Torso Inc
    bool fits(const data_structures::armor_set& set, const std::map<int, data_structures::decoration>& lookup, const user_data::decoration_placement& placement) {
        const std::array<int, 6> slots = {set.get_helmet()->get_decoration_slots(), set.get_plate()->get_decoration_slots(), set.get_gauntlets()->get_decoration_slots(),
                                          set.get_waist()->get_decoration_slots(), set.get_leggings()->get_decoration_slots(), set.get_weapon_decoration_slots()};
        std::map<int, int> placed;
        std::map<int, int> in_plate;
        for (size_t container = 0; container < 6; container++) {
            int used = 0;
            for (const int id : placement.get_containers().at(container)) {
                used += lookup.at(id).get_slot_size();
                placed[id]++;
                in_plate[id] += container == 1 ? 1 : 0;
            }
            if (used > slots.at(container)) {
                return false;
            }
        }
        std::map<int, int> wanted = set.get_equipped_decorations();
        for (const auto& [id, count] : set.get_plate_decorations()) {
            wanted[id] += count;
        }
        std::erase_if(in_plate, [](const auto& entry) {
            return entry.second == 0;
        });
        const bool plate_right = !set.has_torso_inc() || in_plate == set.get_plate_decorations();
        return placement.is_complete() && placed == wanted && plate_right;
    }

    // two chains that meet like those of Knockout Dragonsword: One > Two > Five > Six and Three > Four > Five > Six
    data_structures::weapon_tree merging_tree() {
        using data_structures::step_kind;
        const auto blade = [](const int id, const std::string& name, const std::uint32_t price) {
            return data_structures::weapon(id, name, false, price, 0, data_structures::weapon_class::great_sword);
        };
        std::map<std::pair<int, step_kind>, std::vector<data_structures::material_amount>> materials;
        for (const int id : {1, 3, 5}) {
            materials[{id, step_kind::forge}] = {{100, "Ore", 1}};
        }
        materials[{3, step_kind::ticket}] = {{101, "Ticket", 1}};
        // Seven is a light bowgun on no chain
        materials[{7, step_kind::forge}] = {{100, "Ore", 1}};
        return {{blade(1, "One", 1000), blade(2, "Two", 2000), blade(3, "Three", 1000), blade(4, "Four", 2000), blade(5, "Five", 6000), blade(6, "Six", 9000),
                 data_structures::weapon(7, "Seven", true, 1000, 0, data_structures::weapon_class::light_bowgun)},
                {{1, 2}, {2, 5}, {3, 4}, {4, 5}, {5, 6}}, std::move(materials), {3}};
    }

    std::vector<std::string> path_labels(const data_structures::weapon_tree& tree, const std::vector<user_data::weapon_path>& paths) {
        std::vector<std::string> out;
        for (const user_data::weapon_path& path : paths) {
            out.push_back(path_label(tree, path));
        }
        return out;
    }

    void weapon_paths_in_order() {
        const data_structures::weapon_tree tree = merging_tree();
        const user_data::owned_list nothing({}, {}, {}, {});
        // Five on the second chain is the same way as Five on the first and is left out
        CHECK(path_labels(tree, user_data::weapon_paths(tree, 6, nothing))
              == (std::vector<std::string>{"from Five, forge, 1 step", "from One, forge, 3 steps", "from Three, forge, 3 steps", "from Three, ticket, 3 steps",
                                           "from Three, Felyne, 3 steps"}));
        const std::vector<user_data::weapon_path> paths = user_data::weapon_paths(tree, 6, nothing);
        CHECK(paths.at(1).get_chain() == std::vector<int>({1, 2, 5, 6}) && paths.at(1).get_start_index() == 0);
        CHECK(paths.at(2).get_chain() == std::vector<int>({3, 4, 5, 6}) && paths.at(2).get_start() == data_structures::step_kind::forge);
    }

    void weapon_paths_start_at_owned() {
        const data_structures::weapon_tree tree = merging_tree();
        const user_data::owned_list owned({}, {}, {}, {user_data::owned_weapon(false, "two", std::nullopt), user_data::owned_weapon(true, "Five", std::nullopt)});
        const std::vector<user_data::weapon_path> paths = user_data::weapon_paths(tree, 6, owned);
        // Two is owned, the ranged Five is another weapon of the same name
        CHECK(path_labels(tree, paths)
              == (std::vector<std::string>{"from Five, forge, 1 step", "from Two, owned, 2 steps", "from One, forge, 3 steps", "from Three, forge, 3 steps",
                                           "from Three, ticket, 3 steps", "from Three, Felyne, 3 steps"}));
        // an owned weapon where the chains meet is offered once
        const user_data::owned_list five({}, {}, {}, {user_data::owned_weapon(false, "Five", std::nullopt)});
        CHECK(path_labels(tree, user_data::weapon_paths(tree, 6, five)).front() == "from Five, owned, 1 step");
        CHECK(std::ranges::count(path_labels(tree, user_data::weapon_paths(tree, 6, five)), std::string("from Five, owned, 1 step")) == 1);
        const user_data::weapon_path& from_two = paths.at(1);
        CHECK(from_two.get_start() == data_structures::step_kind::owned && from_two.get_start_index() == 1);
        CHECK(tree.cost(from_two.get_chain(), from_two.get_start_index(), from_two.get_start()).get_total_price() == 3000 + 4500);
    }

    void weapon_paths_are_told_apart_by_the_start() {
        CHECK(user_data::weapon_path({1, 2}, 0, data_structures::step_kind::owned) == user_data::weapon_path({1, 2}, 0, data_structures::step_kind::owned));
        CHECK(!(user_data::weapon_path({1, 2}, 0, data_structures::step_kind::owned) == user_data::weapon_path({1, 2}, 0, data_structures::step_kind::forge)));
    }

    // pieces 1 to 5 by type, piece 6 has no way; the smithy halves the price, upgrades 1 to 3 plus an extended 4
    data_structures::armor_costs cost_armor() {
        using data_structures::step_kind;
        std::vector<data_structures::armor_price> prices;
        std::map<int, std::vector<data_structures::armor_upgrade_step>> upgrades;
        for (int id = 1; id <= 6; id++) {
            prices.emplace_back(id, "piece " + std::to_string(id), 1000 * id, 10);
            upgrades[id] = {{1, 100, {300, "Armor Sphere", 1}, false}, {2, 200, {300, "Armor Sphere", 1}, false},
                            {3, 300, {301, "Armor Sphere+", 1}, false}, {4, 400, {301, "Armor Sphere+", 1}, true}};
        }
        std::map<std::tuple<int, step_kind, int>, std::vector<data_structures::material_amount>> recipes;
        recipes[{1, step_kind::forge, 0}] = {{100, "Ore", 2}};
        recipes[{1, step_kind::ticket, 0}] = {{201, "Ticket", 1}};
        recipes[{2, step_kind::forge, 0}] = {{100, "Ore", 1}};
        recipes[{2, step_kind::forge, 1}] = {{202, "Bone", 3}};
        recipes[{3, step_kind::forge, 0}] = {{100, "Ore", 4}};
        recipes[{4, step_kind::forge, 0}] = {{203, "Scale", 1}};
        recipes[{5, step_kind::forge, 0}] = {{100, "Ore", 1}};
        return {std::move(prices), std::move(recipes), std::move(upgrades), {1}};
    }

    // Fierce Jewel has two recipes, Guard Jewel no price, Old Jewel no recipe
    data_structures::decoration_costs cost_decorations() {
        return {{{7, "Fierce Jewel"}, {8, "Guard Jewel"}, {9, "Old Jewel"}},
                {{7, 750}, {9, 400}},
                {{{7, 0}, {{100, "Ore", 1}, {204, "Dragon Bone", 1}}}, {{7, 1}, {{205, "Gem", 1}}}, {{8, 0}, {{206, "Shell", 2}}}}};
    }

    data_structures::armor_set cost_set(const int leggings = 5) {
        return {card_piece(1, 1, 3, {}), card_piece(2, 2, 3, {}), card_piece(3, 3, 3, {}), card_piece(4, 4, 3, {}), card_piece(leggings, 5, 3, {}), 0, 1};
    }

    user_data::set_cost set_cost_with(const data_structures::armor_set& set, const std::optional<int> weapon_id, const user_data::owned_list& owned,
                                      const user_data::cost_choices& choices = {}) {
        return user_data::cost_of_set(set, weapon_id, owned, choices, cost_armor(), merging_tree(), cost_decorations()).value();
    }

    std::vector<std::string> option_labels(const user_data::cost_row& row, const data_structures::weapon_tree& tree = merging_tree()) {
        std::vector<std::string> out;
        for (const user_data::cost_option& option : row.get_options()) {
            out.push_back(way_label(tree, option.get_way()));
        }
        return out;
    }

    // item id, have, need of each entry
    using need_list = std::vector<std::tuple<int, int, int>>;

    need_list needs(const std::vector<user_data::material_need>& materials) {
        need_list out;
        for (const user_data::material_need& material : materials) {
            out.emplace_back(material.get_item_id(), material.get_have(), material.get_need());
        }
        return out;
    }

    const user_data::owned_list nobody_owns({}, {}, {}, {});

    std::expected<user_data::set_cost, user_data::cost_gap> cost_or_gap(const data_structures::armor_set& set, const std::optional<int> weapon_id) {
        return user_data::cost_of_set(set, weapon_id, nobody_owns, {}, cost_armor(), merging_tree(), cost_decorations());
    }

    void cost_of_unknown_piece_is_a_gap() {
        const data_structures::armor_set set(card_piece(1, 1, 3, {}), card_piece(999999, 2, 3, {}), card_piece(3, 3, 3, {}), card_piece(4, 4, 3, {}), card_piece(5, 5, 3, {}), 0, 1);
        const auto cost = cost_or_gap(set, std::nullopt);
        CHECK(!cost.has_value() && cost.error().get_kind() == user_data::cost_row_kind::piece && cost.error().get_id() == 999999);
    }

    void cost_of_unknown_decoration_is_a_gap() {
        data_structures::armor_set set = cost_set();
        set.set_equipped_decorations({{7, 1}, {999999, 1}});
        const auto cost = cost_or_gap(set, std::nullopt);
        CHECK(!cost.has_value() && cost.error().get_kind() == user_data::cost_row_kind::decoration && cost.error().get_id() == 999999);
    }

    void cost_of_unknown_weapon_is_a_gap() {
        const auto cost = cost_or_gap(cost_set(), 999999);
        CHECK(!cost.has_value() && cost.error().get_kind() == user_data::cost_row_kind::weapon && cost.error().get_id() == 999999);
        CHECK(cost_or_gap(cost_set(), 6).has_value());
    }

    // a save editor can set an attachment of the other class, the card shows Cost unknown instead of ending the program
    void cost_of_bowgun_with_foreign_attachment_is_a_gap() {
        using data_structures::bowgun_state;
        using enum data_structures::bowgun_attachment;
        const user_data::owned_list owned({}, {}, {}, {user_data::owned_weapon(true, "Seven", bowgun_state(1, {shield}))});
        const auto cost = user_data::cost_of_set(cost_set(), 7, owned, {}, cost_armor(), merging_tree(), cost_decorations());
        CHECK(!cost.has_value() && cost.error().get_kind() == user_data::cost_row_kind::weapon && cost.error().get_id() == 7);
    }

    // a hand-edited user file can hold a level below zero
    void cost_of_piece_below_level_zero_is_a_gap() {
        const user_data::owned_list owned({}, {}, {user_data::owned_armor(1, "piece 1", -1)}, {});
        const auto cost = user_data::cost_of_set(cost_set(), std::nullopt, owned, {}, cost_armor(), merging_tree(), cost_decorations());
        CHECK(!cost.has_value() && cost.error().get_kind() == user_data::cost_row_kind::piece && cost.error().get_id() == 1);
    }

    void cost_tables_know_their_ids() {
        CHECK(cost_armor().knows(1) && !cost_armor().knows(999999));
        CHECK(cost_decorations().knows(7) && !cost_decorations().knows(999999));
        CHECK(merging_tree().has_weapon(6) && !merging_tree().has_weapon(999999));
    }

    void cheapest_way_is_chosen() {
        const user_data::set_cost cost = set_cost_with(cost_set(), std::nullopt, nobody_owns);
        const user_data::cost_row& first = cost.get_rows().at(0);
        CHECK(first.get_kind() == user_data::cost_row_kind::piece && first.get_id() == 1 && first.get_name() == "piece 1");
        CHECK(option_labels(first) == std::vector<std::string>({"forge 0", "ticket 0", "Felyne 0"}));
        CHECK(first.get_options().at(2).get_price() == 1000);
        // forge and ticket both cost 500, forge comes first
        CHECK(first.get_chosen() == 0 && first.get_price() == 500);
        const user_data::cost_row& second = cost.get_rows().at(1);
        CHECK(option_labels(second) == std::vector<std::string>({"forge 0", "forge 1"}));
        CHECK(second.get_chosen() == 0 && second.get_price() == 1000);
        CHECK(needs(second.get_materials()) == need_list({{100, 0, 1}}));
        CHECK(cost.get_pieces_price() == 500 + 1000 + 1500 + 2000 + 2500);
        CHECK(!cost.get_rows().at(0).is_owned() && first.get_have() == 0 && first.get_need() == 1);
    }

    // Rusted comes only from a stone and upgrades into Restored; Plain is drawn from the same stone or forged for more
    data_structures::weapon_tree drawing_tree() {
        using data_structures::step_kind;
        const auto blade = [](const int id, const std::string& name, const std::uint32_t price) {
            return data_structures::weapon(id, name, false, price, 0, data_structures::weapon_class::great_sword);
        };
        return {{blade(1, "Rusted", 5000), blade(2, "Restored", 10000), blade(3, "Plain", 3000)}, {{1, 2}}, {{{3, step_kind::forge}, {{100, "Ore", 1}}}}, {},
                {{1, {820, "Flat Ruststone", 1}, 5}, {3, {820, "Flat Ruststone", 1}, 70}}};
    }

    // a draw is counted only where nothing else leads to the weapon
    void drawn_way_is_the_last_choice() {
        using data_structures::step_kind;
        const auto row_of = [](const int id, const user_data::cost_choices& choices) {
            return user_data::cost_of_set(cost_set(), id, nobody_owns, choices, cost_armor(), drawing_tree(), cost_decorations()).value().get_rows().back();
        };
        const user_data::cost_row open = row_of(2, {});
        CHECK(option_labels(open, drawing_tree()) == std::vector<std::string>({"from Rusted, draw, 1 step"}));
        CHECK(open.get_chosen() == 0 && open.get_price() == 1000 + 5000);
        const user_data::weapon_path drawn({1, 2}, 0, step_kind::draw);
        CHECK(user_data::path_from(drawing_tree(), 2, 1, step_kind::draw) == drawn);
        const user_data::cost_row picked = row_of(2, user_data::cost_choices().with_way(user_data::cost_row_kind::weapon, 2, drawn));
        CHECK(picked.get_chosen() == 0 && picked.get_price() == 1000 + 5000);
        CHECK(needs(picked.get_materials()) == need_list({{820, 0, 1}}));
        // the smithy lists the recipe once the stone was obtained
        CHECK(user_data::key_items_of(picked, user_data::smithy_book(), drawing_tree()) == std::set<int>({820}));
        // the draw is cheaper, forging is sure
        const user_data::cost_row plain = row_of(3, {});
        CHECK(option_labels(plain, drawing_tree()) == std::vector<std::string>({"from Plain, forge, 0 steps", "from Plain, draw, 0 steps"}));
        CHECK(plain.get_chosen() == 0 && plain.get_price() == 1500);
    }

    void owned_piece_costs_nothing_but_upgrades() {
        // a plate named piece 1 is another piece
        const user_data::owned_list owned({}, {}, {user_data::owned_armor(2, "piece 1", 3), user_data::owned_armor(1, "Piece 1", 2)}, {});
        const user_data::set_cost cost = set_cost_with(cost_set(), std::nullopt, owned);
        const user_data::cost_row& first = cost.get_rows().at(0);
        CHECK(first.is_owned() && first.get_have() == 1);
        CHECK(first.get_price() == 0 && first.get_materials().empty() && first.get_options().empty() && !first.get_chosen());
        CHECK(first.get_level() == 2);
        CHECK(first.get_upgrade() && first.get_upgrade()->get_total_price() == 300 && first.get_upgrade()->get_defence() == 14);
        CHECK(!cost.get_rows().at(1).is_owned() && cost.get_rows().at(1).get_level() == 0);
        CHECK(cost.get_pieces_price() == 1000 + 1500 + 2000 + 2500);
        CHECK(cost.get_defence_before() == 14 + 4 * 10 && cost.get_defence_after() == 5 * 16);
        CHECK(cost.get_upgrade_price() == 300 + 4 * 600);
    }

    void owned_piece_above_the_top_needs_no_upgrade() {
        const user_data::owned_list owned({}, {}, {user_data::owned_armor(1, "piece 1", 4), user_data::owned_armor(2, "piece 2", 3)}, {});
        const user_data::set_cost cost = set_cost_with(cost_set(), std::nullopt, owned);
        CHECK(cost.get_rows().at(0).get_level() == 4 && !cost.get_rows().at(0).get_upgrade());
        CHECK(cost.get_rows().at(1).get_level() == 3 && !cost.get_rows().at(1).get_upgrade());
        CHECK(cost.get_defence_before() == 18 + 16 + 3 * 10 && cost.get_defence_after() == 18 + 4 * 16);
        CHECK(cost.get_upgrade_price() == 3 * 600);
    }

    void decorations_count_box_and_attached() {
        data_structures::armor_set set = cost_set();
        set.set_equipped_decorations({{7, 3}});
        set.set_plate_decorations({{7, 2}});
        const user_data::set_cost short_of_three = set_cost_with(set, std::nullopt, user_data::owned_list({}, {{"fierce jewel", 1, 1}}, {}, {}));
        const user_data::cost_row& row = short_of_three.get_rows().at(5);
        CHECK(row.get_kind() == user_data::cost_row_kind::decoration && row.get_id() == 7 && row.get_name() == "Fierce Jewel");
        CHECK(row.get_have() == 2 && row.get_need() == 5);
        CHECK(option_labels(row) == std::vector<std::string>({"0", "1"}));
        CHECK(row.get_chosen() == 0 && row.get_price() == 3 * 375);
        CHECK(needs(row.get_materials()) == need_list({{100, 0, 3}, {204, 0, 3}}));
        CHECK(short_of_three.get_decorations_price() == 3 * 375);
        const user_data::set_cost enough = set_cost_with(set, std::nullopt, user_data::owned_list({}, {{"Fierce Jewel", 4, 1}}, {}, {}));
        const user_data::cost_row& full = enough.get_rows().at(5);
        CHECK(full.get_have() == 5 && full.get_price() == 0 && full.get_materials().empty() && full.get_options().empty());
        CHECK(enough.get_decorations_price() == 0);
        // the ones in the equipment are the fewest the hunter can have
        CHECK(full.get_attached() == 1 && row.get_attached() == 1);
        CHECK(enough.get_rows().at(0).get_attached() == 0);
    }

    void materials_add_up_with_have() {
        data_structures::armor_set set = cost_set();
        set.set_equipped_decorations({{7, 1}});
        const user_data::owned_list owned({{"ore", 12}, {"Scale", 0}}, {}, {}, {});
        const user_data::set_cost cost = set_cost_with(set, 6, owned);
        // Ore: piece 1 2, piece 2 1, piece 3 4, piece 5 1, the jewel 1, Five 1
        CHECK(needs(cost.get_materials()) == need_list({{100, 12, 10}, {203, 0, 1}, {204, 0, 1}}));
        CHECK(cost.get_materials().at(0).is_covered() && !cost.get_materials().at(1).is_covered());
        CHECK(cost.get_materials().at(0).get_name() == "Ore");
        CHECK(needs(cost.get_rows().at(0).get_materials()) == need_list({{100, 12, 2}}));
        CHECK(cost.get_total_price() == 7500 + 375 + 7500);
    }

    void upgrade_sums_every_piece() {
        const user_data::set_cost cost = set_cost_with(cost_set(), std::nullopt, user_data::owned_list({{"Armor Sphere", 3}}, {}, {}, {}));
        CHECK(cost.get_upgrade_price() == 5 * 600);
        CHECK(needs(cost.get_upgrade_materials()) == need_list({{300, 3, 10}, {301, 0, 5}}));
        CHECK(cost.get_defence_before() == 50 && cost.get_defence_after() == 80);
        CHECK(cost.get_rows().at(4).get_upgrade()->get_steps().size() == 3);
    }

    void piece_without_way_is_unknown() {
        data_structures::armor_set set = cost_set(6);
        set.set_equipped_decorations({{7, 1}});
        const user_data::set_cost cost = set_cost_with(set, 6, nobody_owns);
        const user_data::cost_row& legs = cost.get_rows().at(4);
        CHECK(legs.get_id() == 6 && !legs.get_price() && legs.get_options().empty() && legs.get_materials().empty());
        CHECK(cost.has_unknown(user_data::cost_row_kind::piece));
        CHECK(!cost.has_unknown(user_data::cost_row_kind::decoration) && !cost.has_unknown(user_data::cost_row_kind::weapon));
        CHECK(cost.get_pieces_price() == 500 + 1000 + 1500 + 2000);
        CHECK(cost.get_decorations_price() == 375 && cost.get_weapon_price() == 7500);
        CHECK(cost.get_upgrade_price() == 5 * 600);
    }

    void decoration_without_price_is_unknown() {
        data_structures::armor_set set = cost_set();
        set.set_equipped_decorations({{9, 1}, {8, 2}, {7, 1}});
        const user_data::set_cost cost = set_cost_with(set, std::nullopt, nobody_owns);
        CHECK(cost.get_rows().size() == 8);
        const user_data::cost_row& guard = cost.get_rows().at(6);
        CHECK(guard.get_name() == "Guard Jewel" && !guard.get_price());
        CHECK(option_labels(guard) == std::vector<std::string>({"0"}));
        CHECK(needs(guard.get_materials()) == need_list({{206, 0, 4}}));
        const user_data::cost_row& old = cost.get_rows().at(7);
        CHECK(old.get_name() == "Old Jewel" && !old.get_price() && old.get_options().empty());
        CHECK(cost.has_unknown(user_data::cost_row_kind::decoration) && !cost.has_unknown(user_data::cost_row_kind::piece));
        CHECK(cost.get_decorations_price() == 375);
    }

    // cost_set with one Fierce Jewel, a choice of every kind and a target for Seven
    user_data::cost_choices every_kind_of_choice() {
        using data_structures::step_kind;
        using user_data::cost_row_kind;
        return user_data::cost_choices()
            .with_way(cost_row_kind::piece, 1, data_structures::piece_choice(1, step_kind::felyne, 0))
            .with_way(cost_row_kind::piece, 2, data_structures::piece_choice(2, step_kind::forge, 1))
            .with_way(cost_row_kind::decoration, 7, 1)
            .with_way(cost_row_kind::weapon, 6, user_data::weapon_path({3, 4, 5, 6}, 1, step_kind::owned))
            .with_bowgun_target(7, data_structures::bowgun_state(4, {data_structures::bowgun_attachment::silencer}));
    }

    void named_choices_round_trip() {
        using data_structures::step_kind;
        using user_data::cost_row_kind;
        data_structures::armor_set set = cost_set();
        set.set_equipped_decorations({{7, 1}});
        const user_data::cost_choices choices = every_kind_of_choice();
        const user_data::named_choices named = user_data::named_choices_of(choices, set, cost_decorations(), merging_tree());
        CHECK(named.get_ways().size() == 4 && named.get_bowgun_targets().size() == 1);
        CHECK(std::ranges::contains(named.get_ways(), user_data::named_row_way(cost_row_kind::weapon, "Six",
                                                                               user_data::named_weapon_path({"Three", "Four", "Five", "Six"}, 1, step_kind::owned))));
        CHECK(std::ranges::contains(named.get_ways(), user_data::named_row_way(cost_row_kind::decoration, "Fierce Jewel", 1)));
        CHECK(std::ranges::contains(named.get_ways(), user_data::named_row_way(cost_row_kind::piece, "piece 2", user_data::named_piece_way(step_kind::forge, 1))));
        CHECK(named.get_bowgun_targets().contains("Seven"));
        const user_data::cost_choices back = user_data::choices_of(named, set, cost_decorations(), merging_tree());
        CHECK(back.get_ways() == choices.get_ways());
        CHECK(back.get_bowgun_targets() == choices.get_bowgun_targets());
    }

    void choices_of_drops_what_is_missing() {
        using data_structures::step_kind;
        using user_data::cost_row_kind;
        data_structures::armor_set set = cost_set();
        set.set_equipped_decorations({{7, 1}});
        const user_data::named_choices named(
            {
                user_data::named_row_way(cost_row_kind::weapon, "Six", user_data::named_weapon_path({"Three", "No Such Blade", "Five", "Six"}, 0, step_kind::forge)),
                // a chain that does not lead to the weapon of its row
                user_data::named_row_way(cost_row_kind::weapon, "Five", user_data::named_weapon_path({"One", "Two"}, 0, step_kind::forge)),
                user_data::named_row_way(cost_row_kind::piece, "piece 9", user_data::named_piece_way(step_kind::forge, 0)),
                // a jewel the set does not have
                user_data::named_row_way(cost_row_kind::decoration, "Old Jewel", 0),
            },
            {{"No Such Bowgun", data_structures::bowgun_state(1, {})}});
        const user_data::cost_choices back = user_data::choices_of(named, set, cost_decorations(), merging_tree());
        CHECK(back.get_ways().empty());
        CHECK(back.get_bowgun_targets().empty());
    }

    void goal_name_from_skills() {
        const std::vector<data_structures::skill_threshold> reached = {
            {1, 1, "Guts", 10}, {2, 2, "Hunger Up (Small)", -10}, {3, 3, "Focus", 10}};
        CHECK(user_data::goal_name({"Attack Up (Large)", "Evasion +1"}, reached) == "Attack Up (Large), Evasion +1");
        CHECK(user_data::goal_name({}, reached) == "Guts, Focus");
        CHECK(user_data::goal_name({}, {{2, 2, "Hunger Up (Small)", -10}}) == "Set");
    }

    void progress_counts_the_goal() {
        data_structures::armor_set set = cost_set();
        set.set_equipped_decorations({{7, 2}});
        std::vector<user_data::owned_armor> all;
        for (int type = 1; type <= 5; type++) {
            all.emplace_back(type, "piece " + std::to_string(type), 0);
        }
        const user_data::owned_list two({}, {{"Fierce Jewel", 1, 0}}, {all.at(0), all.at(1)}, {});
        const user_data::set_cost partly = set_cost_with(set, std::nullopt, two);
        const user_data::goal_progress progress = user_data::progress_of(partly);
        CHECK(progress.get_owned_count() == 2);
        CHECK(progress.get_pieces_owned() == (std::array<bool, 5>{true, true, false, false, false}));
        CHECK(!progress.get_weapon_owned().has_value());
        CHECK(!progress.is_done() && !progress.has_unknown());
        CHECK(progress.get_price() == partly.get_total_price() && progress.get_price() > 0);
        const user_data::owned_list everything({}, {{"Fierce Jewel", 1, 1}}, all, {});
        CHECK(user_data::progress_of(set_cost_with(set, std::nullopt, everything)).is_done());
        // the hunter has everything but Six
        const user_data::goal_progress without_six = user_data::progress_of(set_cost_with(set, 6, everything));
        CHECK(without_six.get_weapon_owned() == false && !without_six.is_done());
        const user_data::owned_list with_six({}, {{"Fierce Jewel", 1, 1}}, all, {user_data::owned_weapon(false, "Six", std::nullopt)});
        CHECK(user_data::progress_of(set_cost_with(set, 6, with_six)).is_done());
        // one jewel short
        const user_data::owned_list short_one({}, {{"Fierce Jewel", 1, 0}}, all, {});
        CHECK(!user_data::progress_of(set_cost_with(set, std::nullopt, short_one)).is_done());
        // piece 6 has no way
        CHECK(user_data::progress_of(set_cost_with(cost_set(6), std::nullopt, nobody_owns)).has_unknown());
    }

    void player_choice_wins() {
        using data_structures::step_kind;
        using user_data::cost_row_kind;
        data_structures::armor_set set = cost_set();
        set.set_equipped_decorations({{7, 1}});
        const user_data::cost_choices choices = user_data::cost_choices()
                                                    .with_way(cost_row_kind::piece, 1, data_structures::piece_choice(1, step_kind::felyne, 0))
                                                    .with_way(cost_row_kind::piece, 2, data_structures::piece_choice(2, step_kind::ticket, 0))
                                                    .with_way(cost_row_kind::decoration, 7, 1)
                                                    .with_way(cost_row_kind::weapon, 6, user_data::weapon_path({1, 2, 5, 6}, 0, step_kind::forge));
        const user_data::set_cost cost = set_cost_with(set, 6, nobody_owns, choices);
        CHECK(cost.get_rows().at(0).get_chosen() == 2 && cost.get_rows().at(0).get_price() == 1000);
        // piece 2 has no ticket recipe, the choice is ignored
        CHECK(cost.get_rows().at(1).get_chosen() == 0 && cost.get_rows().at(1).get_price() == 1000);
        CHECK(needs(cost.get_rows().at(5).get_materials()) == need_list({{205, 0, 1}}));
        CHECK(cost.get_rows().at(6).get_chosen() == 1 && cost.get_weapon_price() == 9000);
        CHECK(choices.find(cost_row_kind::piece, 1) == user_data::cost_way(data_structures::piece_choice(1, step_kind::felyne, 0)));
        CHECK(!choices.find(cost_row_kind::piece, 3) && !choices.find(cost_row_kind::decoration, 1));
        // the first choice is replaced
        CHECK(choices.with_way(cost_row_kind::decoration, 7, 0).find(cost_row_kind::decoration, 7) == user_data::cost_way(0));
    }

    void choice_survives_owning() {
        const user_data::cost_choices choices =
            user_data::cost_choices().with_way(user_data::cost_row_kind::piece, 1, data_structures::piece_choice(1, data_structures::step_kind::felyne, 0));
        const user_data::owned_list owned({}, {}, {user_data::owned_armor(1, "piece 1", 0)}, {});
        const user_data::set_cost owning = set_cost_with(cost_set(), std::nullopt, owned, choices);
        CHECK(owning.get_rows().at(0).is_owned() && owning.get_rows().at(0).get_price() == 0);
        const user_data::set_cost again = set_cost_with(cost_set(), std::nullopt, nobody_owns, choices);
        CHECK(again.get_rows().at(0).get_chosen() == 2 && again.get_rows().at(0).get_price() == 1000);
    }

    // having Two and upgrading costs as much as forging Five, the hunter's own weapon is used
    void owned_weapon_wins_a_tie() {
        const user_data::set_cost cost = set_cost_with(cost_set(), 6, user_data::owned_list({}, {}, {}, {user_data::owned_weapon(false, "Two", std::nullopt)}));
        const user_data::cost_row& weapon = cost.get_rows().back();
        CHECK(weapon.get_options().at(0).get_price() == weapon.get_options().at(1).get_price());
        CHECK(weapon.get_chosen() == 1 && option_labels(weapon).at(1) == "from Two, owned, 2 steps");
        CHECK(weapon.get_price() == 7500 && weapon.get_materials().empty());
    }

    void no_weapon_no_weapon_row() {
        const user_data::set_cost none = set_cost_with(cost_set(), std::nullopt, nobody_owns);
        CHECK(none.get_rows().size() == 5 && none.get_weapon_price() == 0 && !none.has_unknown(user_data::cost_row_kind::weapon));
        const user_data::set_cost six = set_cost_with(cost_set(), 6, nobody_owns);
        const user_data::cost_row& weapon = six.get_rows().back();
        CHECK(weapon.get_kind() == user_data::cost_row_kind::weapon && weapon.get_id() == 6 && weapon.get_name() == "Six");
        CHECK(weapon.get_options().size() == 5 && weapon.get_chosen() == 0 && option_labels(weapon).at(0) == "from Five, forge, 1 step");
        CHECK(weapon.get_price() == 7500 && six.get_weapon_price() == 7500 && !weapon.get_upgrade());
        CHECK(needs(weapon.get_materials()) == need_list({{100, 0, 1}}));
        const user_data::set_cost have = set_cost_with(cost_set(), 6, user_data::owned_list({}, {}, {}, {user_data::owned_weapon(false, "six", std::nullopt)}));
        const user_data::cost_row& owned = have.get_rows().back();
        CHECK(owned.is_owned() && owned.get_price() == 0 && owned.get_options().empty() && owned.get_materials().empty());
        CHECK(owned.get_have() == 1 && owned.get_need() == 1);
    }

    // weapon id, level and column of each node
    std::vector<std::tuple<int, int, int>> node_places(const user_data::weapon_tree_layout& layout) {
        std::vector<std::tuple<int, int, int>> out;
        for (const user_data::weapon_tree_node& node : layout.get_nodes()) {
            out.emplace_back(node.get_weapon_id(), node.get_level(), node.get_column());
        }
        return out;
    }

    void layout_of_merging_chains() {
        const user_data::weapon_tree_layout layout = user_data::layout_chains(merging_tree().chains_to(6));
        CHECK(layout.get_levels() == 4 && layout.get_widest() == 2);
        CHECK(node_places(layout) == (std::vector<std::tuple<int, int, int>>{{1, 0, 0}, {3, 0, 1}, {2, 1, 0}, {4, 1, 1}, {5, 2, 0}, {6, 3, 0}}));
        CHECK(layout.get_edges() == (std::vector<std::pair<int, int>>{{1, 2}, {2, 5}, {5, 6}, {3, 4}, {4, 5}}));
        CHECK(layout.find(4) != nullptr && layout.find(4)->get_level() == 1 && layout.find(7) == nullptr);
    }

    void layout_of_uneven_chains() {
        const user_data::weapon_tree_layout layout = user_data::layout_chains({{1, 2, 3}, {4, 3}});
        CHECK(node_places(layout) == (std::vector<std::tuple<int, int, int>>{{1, 0, 0}, {2, 1, 0}, {4, 1, 1}, {3, 2, 0}}));
        CHECK(layout.get_edges() == (std::vector<std::pair<int, int>>{{1, 2}, {2, 3}, {4, 3}}));
    }

    void layout_of_a_lone_weapon() {
        const user_data::weapon_tree_layout layout = user_data::layout_chains({{7}});
        CHECK(node_places(layout) == (std::vector<std::tuple<int, int, int>>{{7, 0, 0}}));
        CHECK(layout.get_edges().empty() && layout.get_levels() == 1 && layout.get_widest() == 1);
    }

    // 5 becomes 6 and 8, both become 9, 6 also becomes 10; 8 goes back into 5 and 5 back into 4, which also becomes 12
    void layout_around_a_weapon() {
        const std::map<int, std::vector<int>> upgrades = {{4, {5, 12}}, {5, {6, 8, 4}}, {6, {9, 10}}, {8, {5, 11}}, {11, {9}}};
        const std::vector<int> none;
        const user_data::weapon_tree_layout layout = user_data::layout_around({{1, 2, 5}, {4, 5}}, [&](const int id) -> const std::vector<int>& {
            const auto found = upgrades.find(id);
            return found != upgrades.end() ? found->second : none;
        });
        CHECK(layout.get_target_level() == 2 && layout.get_levels() == 6 && layout.get_widest() == 3);
        CHECK(node_places(layout) == (std::vector<std::tuple<int, int, int>>{{1, 0, 0}, {2, 1, 0}, {4, 1, 1}, {5, 2, 0}, {6, 3, 0}, {8, 3, 1}, {12, 3, 2}, {10, 4, 0}, {11, 4, 1}, {9, 5, 0}}));
        CHECK(layout.get_edges() == (std::vector<std::pair<int, int>>{{1, 2}, {2, 5}, {4, 5}, {5, 6}, {6, 9}, {6, 10}, {5, 8}, {8, 5}, {8, 11}, {11, 9}, {5, 4}, {4, 12}}));
        const user_data::weapon_tree_layout lone = user_data::layout_around({{7}}, [&](int) -> const std::vector<int>& { return none; });
        CHECK(lone.get_nodes().size() == 1 && lone.get_target_level() == 0 && lone.get_edges().empty());
        CHECK(user_data::layout_chains({{1, 2, 3}, {4, 3}}).get_target_level() == 2);
    }

    void swap_list_by_kind_and_slots() {
        const auto weapon = [](const int id, const std::string& name, const bool ranged, const int slots) {
            return data_structures::weapon(id, name, ranged, 1000, slots, ranged ? data_structures::weapon_class::bow : data_structures::weapon_class::hammer);
        };
        const data_structures::weapon_tree tree({weapon(1, "Bravo", false, 1), weapon(2, "Alpha", false, 3), weapon(3, "Charlie", false, 0), weapon(4, "Delta", true, 2)},
                                                {}, {}, {});
        std::vector<std::string> names;
        for (const data_structures::weapon& found : user_data::swap_weapons(tree, false, 1)) {
            names.push_back(found.get_name());
        }
        CHECK(names == std::vector<std::string>({"Alpha", "Bravo"}));
        CHECK(user_data::swap_weapons(tree, true, 2).size() == 1 && user_data::swap_weapons(tree, true, 3).empty());
    }

    void path_from_takes_the_first_chain() {
        using data_structures::step_kind;
        const data_structures::weapon_tree tree = merging_tree();
        CHECK(user_data::path_from(tree, 6, 5, step_kind::forge) == user_data::weapon_path({1, 2, 5, 6}, 2, step_kind::forge));
        CHECK(!user_data::path_from(tree, 6, 4, step_kind::forge));
        CHECK(user_data::path_from(tree, 6, 4, step_kind::owned) == user_data::weapon_path({3, 4, 5, 6}, 1, step_kind::owned));
        CHECK(user_data::path_from(tree, 6, 3, step_kind::ticket) == user_data::weapon_path({3, 4, 5, 6}, 0, step_kind::ticket));
        CHECK(!user_data::path_from(tree, 6, 7, step_kind::owned));
    }

    void knockout_tree_on_real_data(const std::filesystem::path& file) {
        const user_data::loaded_game game = user_data::loaded_game::load(file);
        const data_structures::weapon_tree& weapons = game.get_weapons();
        const auto id_of = [&](const std::string& name) { return weapons.find(name) ? weapons.find(name)->get_id() : -1; };
        const user_data::weapon_tree_layout layout = user_data::layout_chains(weapons.chains_to(id_of("Knockout Dragonsword")));
        CHECK(layout.get_levels() == 9);
        const auto level = [&](const std::string& name) { return layout.find(id_of(name)) ? layout.find(id_of(name))->get_level() : -1; };
        CHECK(level("Bone Blade") == 0 && level("Bone") == 0 && level("Knockout Dragonsword") == 8);
        CHECK(level("Fire Dragonsword") >= 0 && level("Fire Dragonsword") < level("Red Dragonsword"));
        const std::vector<data_structures::weapon> swaps = user_data::swap_weapons(weapons, false, 1);
        CHECK(std::ranges::contains(swaps, std::string("Knockout Dragonsword"), &data_structures::weapon::get_name));
        CHECK(std::ranges::none_of(swaps, [](const data_structures::weapon& weapon) { return weapon.is_ranged() || weapon.get_decoration_slots() < 1; }));
    }

    // every weapon of the chains once, every edge downwards; prints the highest and the widest tree
    void every_weapon_tree_lays_out(const std::filesystem::path& file) {
        const user_data::loaded_game game = user_data::loaded_game::load(file);
        const data_structures::weapon_tree& weapons = game.get_weapons();
        std::pair<int, std::string> highest = {0, ""};
        std::pair<int, std::string> widest = {0, ""};
        int bad = 0;
        for (const data_structures::weapon& weapon : weapons.get_weapons()) {
            const std::vector<std::vector<int>> chains = weapons.chains_to(weapon.get_id());
            const user_data::weapon_tree_layout layout = user_data::layout_chains(chains);
            std::set<int> ids;
            for (const std::vector<int>& chain : chains) {
                ids.insert(chain.begin(), chain.end());
            }
            bool good = layout.get_nodes().size() == ids.size();
            for (const int id : ids) {
                good = good && std::ranges::count(layout.get_nodes(), id, &user_data::weapon_tree_node::get_weapon_id) == 1;
            }
            for (const auto& [from, to] : layout.get_edges()) {
                good = good && layout.find(from) && layout.find(to) && layout.find(from)->get_level() < layout.find(to)->get_level();
            }
            bad += good ? 0 : 1;
            highest = std::max(highest, std::pair(layout.get_levels(), weapon.get_name()));
            widest = std::max(widest, std::pair(layout.get_widest(), weapon.get_name()));
        }
        CHECK(bad == 0);
        std::cout << "highest weapon tree: " << highest.second << ", " << highest.first << " levels; widest: " << widest.second << ", " << widest.first << " nodes\n";
    }

    // every edge among the ancestors and the descendants once, by the tables; an edge goes up only beside its reverse
    void every_weapon_family_lays_out(const std::filesystem::path& file) {
        const user_data::loaded_game game = user_data::loaded_game::load(file);
        const user_data::reference_catalog catalog(game, user_data::reference_book::load(file));
        std::map<int, std::set<int>> above;
        std::map<int, std::set<int>> below;
        const common::sqlite_database database = common::sqlite_database::open_read_only(file);
        common::sqlite_statement rows = database.prepare("SELECT FROM_ID, TO_ID FROM WEAPON_UPGRADE");
        while (rows.step()) {
            below[rows.column_int(0)].insert(rows.column_int(1));
            above[rows.column_int(1)].insert(rows.column_int(0));
        }
        const auto reached = [](const std::map<int, std::set<int>>& steps, const int from) {
            std::set<int> out = {from};
            std::vector<int> open = {from};
            while (!open.empty()) {
                const int id = open.back();
                open.pop_back();
                if (const auto found = steps.find(id); found != steps.end()) {
                    for (const int other : found->second) {
                        if (out.insert(other).second) {
                            open.push_back(other);
                        }
                    }
                }
            }
            return out;
        };
        int bad = 0;
        std::size_t largest = 0;
        for (const data_structures::weapon& weapon : game.get_weapons().get_weapons()) {
            const int id = weapon.get_id();
            const user_data::weapon_tree_layout layout =
                user_data::layout_around(game.get_weapons().chains_to(id), [&](const int one) -> const std::vector<int>& { return catalog.upgrades_of(one); });
            std::set<int> expected = reached(above, id);
            expected.merge(reached(below, id));
            std::set<int> shown;
            for (const user_data::weapon_tree_node& node : layout.get_nodes()) {
                shown.insert(node.get_weapon_id());
            }
            bool good = shown == expected && shown.size() == layout.get_nodes().size() && layout.find(id)->get_level() == layout.get_target_level();
            const std::set<std::pair<int, int>> edges(layout.get_edges().begin(), layout.get_edges().end());
            good = good && edges.size() == layout.get_edges().size();
            for (const int one : reached(below, id)) {
                for (const int next : below.contains(one) ? below.at(one) : std::set<int>()) {
                    good = good && edges.contains({one, next});
                }
            }
            for (const auto& [from, to] : edges) {
                good = good && below.at(from).contains(to) && (layout.find(from)->get_level() < layout.find(to)->get_level() || edges.contains({to, from}));
            }
            bad += good ? 0 : 1;
            largest = std::max(largest, shown.size());
        }
        CHECK(bad == 0);
        CHECK(largest == 92);
    }

    // Seven costs 1000, a tenth is 100: level ups 200, 300, 800, 1500, silencer 300, zoom scope 100
    void bowgun_refit_counts_in_upgrade() {
        using data_structures::bowgun_state;
        const user_data::set_cost cost = set_cost_with(cost_set(), 7, nobody_owns);
        const user_data::cost_row& weapon = cost.get_rows().back();
        CHECK(weapon.get_refit().has_value());
        if (!weapon.get_refit()) {
            return;
        }
        CHECK(weapon.get_refit()->get_from() == bowgun_state() && weapon.get_refit()->get_to() == bowgun_state(4, {}));
        CHECK(weapon.get_refit()->get_price() == 2800);
        CHECK(cost.get_upgrade_price() == set_cost_with(cost_set(), std::nullopt, nobody_owns).get_upgrade_price() + 2800);
    }

    void owned_bowgun_upgrades_from_its_state() {
        using data_structures::bowgun_state;
        using enum data_structures::bowgun_attachment;
        const user_data::owned_list owned({}, {}, {}, {user_data::owned_weapon(true, "Seven", bowgun_state(1, {silencer}))});
        const user_data::cost_row weapon = set_cost_with(cost_set(), 7, owned).get_rows().back();
        CHECK(weapon.get_price() == 0 && weapon.get_refit().has_value());
        CHECK(weapon.get_refit() && weapon.get_refit()->get_from() == bowgun_state(1, {silencer}) && weapon.get_refit()->get_to() == bowgun_state(4, {silencer}));
        CHECK(weapon.get_refit() && weapon.get_refit()->get_price() == 2600);
    }

    void bowgun_target_is_the_players() {
        using data_structures::bowgun_state;
        using enum data_structures::bowgun_attachment;
        const user_data::cost_choices choices = user_data::cost_choices().with_bowgun_target(7, bowgun_state(4, {silencer, zoom_scope}));
        const user_data::cost_row weapon = set_cost_with(cost_set(), 7, nobody_owns, choices).get_rows().back();
        CHECK(weapon.get_refit() && weapon.get_refit()->get_to() == bowgun_state(4, {silencer, zoom_scope}) && weapon.get_refit()->get_price() == 3200);
    }

    // the Owned list changed after the choice: the stage is above the target, the default holds
    void bowgun_target_below_owned_falls_back() {
        using data_structures::bowgun_state;
        const user_data::cost_choices choices = user_data::cost_choices().with_bowgun_target(7, bowgun_state(2, {}));
        const user_data::owned_list owned({}, {}, {}, {user_data::owned_weapon(true, "Seven", bowgun_state(3, {}))});
        const user_data::cost_row weapon = set_cost_with(cost_set(), 7, owned, choices).get_rows().back();
        CHECK(weapon.get_refit() && weapon.get_refit()->get_to() == bowgun_state(4, {}) && weapon.get_refit()->get_price() == 1500);
    }

    void without_weapon_forgets_way_and_target() {
        using data_structures::bowgun_state;
        const user_data::cost_choices choices = user_data::cost_choices()
                                                    .with_way(user_data::cost_row_kind::weapon, 7, user_data::weapon_path({7}, 0, data_structures::step_kind::forge))
                                                    .with_bowgun_target(7, bowgun_state(1, {}))
                                                    .with_way(user_data::cost_row_kind::weapon, 6, user_data::weapon_path({1, 2, 5, 6}, 0, data_structures::step_kind::forge));
        const user_data::cost_choices without = choices.without_weapon(7);
        CHECK(!without.find(user_data::cost_row_kind::weapon, 7) && !without.find_bowgun_target(7));
        CHECK(without.find(user_data::cost_row_kind::weapon, 6).has_value());
        CHECK(choices.find_bowgun_target(7) == bowgun_state(1, {}));
    }

    void no_refit_for_other_weapons() {
        CHECK(!set_cost_with(cost_set(), 6, nobody_owns).get_rows().back().get_refit());
        CHECK(!set_cost_with(cost_set(), 6, nobody_owns).get_rows().front().get_refit());
    }

    // the prices of the game's Improve Weapon menu, set-search/tests/known_sets.cpp
    void bowgun_refit_on_real_data(const std::filesystem::path& file) {
        using data_structures::bowgun_state;
        using enum data_structures::bowgun_attachment;
        const user_data::loaded_game game = user_data::loaded_game::load(file);
        const std::optional<data_structures::weapon> bone = game.get_weapons().find("Bone Shooter");
        const std::optional<data_structures::weapon> barrel = game.get_weapons().find("Shooter's Barrel");
        CHECK(bone.has_value() && barrel.has_value());
        if (!bone || !barrel) {
            return;
        }
        const auto row = [&](const int id, const user_data::owned_list& owned) {
            return user_data::cost_of_set(cost_set(), id, owned, {}, game.get_armor_costs(false), game.get_weapons(), game.get_decoration_costs()).value().get_rows().back();
        };
        const user_data::cost_row bone_row = row(bone->get_id(), nobody_owns);
        CHECK(bone_row.get_refit() && bone_row.get_refit()->get_price() == 3920);
        const user_data::cost_row barrel_row =
            row(barrel->get_id(), user_data::owned_list({}, {}, {}, {user_data::owned_weapon(true, "Shooter's Barrel", bowgun_state(1, {long_barrel}))}));
        CHECK(barrel_row.get_refit() && barrel_row.get_refit()->get_to() == bowgun_state(4, {long_barrel}) && barrel_row.get_refit()->get_price() == 2340);
    }

    // the lengths or bonuses as one line
    template <typename Range>
    std::string joined(const Range& numbers) {
        std::string out;
        for (const int number : numbers) {
            out += (out.empty() ? "" : " ") + std::to_string(number);
        }
        return out;
    }

    std::string sharpness_text(const user_data::weapon_values& values) {
        return values.get_sharpness() ? joined(*values.get_sharpness()) : "none";
    }

    std::string attribute_line(const user_data::weapon_values& values) {
        std::string out;
        for (const user_data::attribute_value& one : values.get_attributes()) {
            out += (out.empty() ? "" : ", ") + user_data::attribute_name(one.get_kind()) + " " + std::to_string(one.get_value());
        }
        return out;
    }

    std::string bonus_line(const user_data::weapon_values& values) {
        std::vector<int> out;
        for (const user_data::bow_shot& shot : values.get_shots()) {
            out.push_back(shot.get_bonus());
        }
        return joined(out);
    }

    // values no weapon of the game has together, for the bounds
    void weapon_values_keep_their_bounds() {
        using enum data_structures::weapon_class;
        using data_structures::bowgun_attachment;
        using data_structures::bowgun_state;
        const std::array<int, 7> bounds = {50, 100, 150, 200, 250, 300, 450};
        const auto blade = [&](const int level, const int affinity) {
            return user_data::weapon_stats(great_sword, 100, 480, 0, affinity, {}, user_data::weapon_sharpness(level, bounds), std::nullopt, {});
        };
        // level 0 has nothing to lose and level 6 nothing to gain
        CHECK(user_data::weapon_with_skills(blade(0, 0), {30}, {}).sharpness_change() == 0);
        CHECK(user_data::weapon_with_skills(blade(0, 0), {30}, {}).top_colour() == 2);
        CHECK(user_data::weapon_with_skills(blade(6, 0), {29}, {}).sharpness_change() == 0);
        CHECK(user_data::weapon_with_skills(blade(5, 0), {29}, {}).sharpness_change() == 50);
        // the colour adds only to an affinity above 0: green 0, blue 5, white and purple 10
        CHECK(user_data::weapon_with_skills(blade(1, 10), {}, {}).get_plain().get_affinity() == 10);
        CHECK(user_data::weapon_with_skills(blade(2, 10), {}, {}).get_plain().get_affinity() == 15);
        CHECK(user_data::weapon_with_skills(blade(3, 10), {}, {}).get_plain().get_affinity() == 20);
        CHECK(user_data::weapon_with_skills(blade(6, 10), {}, {}).get_plain().get_affinity() == 20);
        CHECK(user_data::weapon_with_skills(blade(3, 0), {}, {}).get_plain().get_affinity() == 0);
        CHECK(user_data::weapon_with_skills(blade(3, 0), {32}, {}).get_with_skills().get_affinity() == 20);
        CHECK(user_data::weapon_with_skills(blade(3, 10), {35}, {}).get_with_skills().get_affinity() == 15);
        CHECK(user_data::weapon_with_skills(blade(3, 10), {36}, {}).get_with_skills().get_affinity() == 0);
        // the raw attack never falls below 1
        const user_data::weapon_stats weak(great_sword, 10, 480, 0, 0, {}, user_data::weapon_sharpness(0, bounds), std::nullopt, {});
        CHECK(user_data::weapon_with_skills(weak, {81}, {}).get_with_skills().get_attack() == 4);

        const user_data::weapon_stats bowgun(light_bowgun, 100, 120, 0, 0, {}, std::nullopt, user_data::bowgun_stats(7, 4, {0, 10, 20, 30, 50}), {});
        const user_data::weapon_values quick = user_data::weapon_with_skills(bowgun, {49, 54}, bowgun_state(0, {bowgun_attachment::silencer})).get_with_skills();
        CHECK(quick.get_reload() == 9 && quick.get_recoil() == 6);
        const user_data::weapon_in_set silent = user_data::weapon_with_skills(bowgun, {50}, bowgun_state(0, {bowgun_attachment::silencer}));
        CHECK(silent.get_plain().get_recoil() == 5 && silent.get_with_skills().get_reload() == 6);
        CHECK(user_data::weapon_with_skills(bowgun, {53, 217}, {}).get_with_skills().get_recoil() == 1);
        // the long barrel adds a fifteenth, the shield and the scope nothing
        CHECK(user_data::weapon_with_skills(bowgun, {}, bowgun_state(4, {bowgun_attachment::long_barrel})).get_plain().get_attack() == 187);
        CHECK(user_data::weapon_with_skills(bowgun, {}, bowgun_state(0, {bowgun_attachment::zoom_scope})).get_plain().get_attack() == 120);
        CHECK(silent.top_colour() == -1 && silent.sharpness_change() == 0 && !silent.get_plain().get_sharpness());

        const user_data::weapon_stats piercing(bow, 100, 120, 0, 0, {}, std::nullopt, std::nullopt, {user_data::bow_shot(10, false), user_data::bow_shot(14, true)});
        const user_data::weapon_in_set drawn = user_data::weapon_with_skills(piercing, {56, 170}, {});
        CHECK(bonus_line(drawn.get_with_skills()) == "10 10" && bonus_line(drawn.get_plain()) == "0");
        CHECK(drawn.get_with_skills().get_shots().back().is_from_skill() && !drawn.get_with_skills().get_shots().front().is_from_skill());
    }

    void weapon_words_name_every_value() {
        CHECK(user_data::reload_name(0) == "Slowest" && user_data::reload_name(5) == "Normal" && user_data::reload_name(9) == "Fastest");
        CHECK(user_data::recoil_name(0) == "Strongest" && user_data::recoil_name(2) == "Moderate" && user_data::recoil_name(6) == "Weakest");
        CHECK(user_data::shot_name(0) == "Rapid 1" && user_data::shot_name(5) == "Scatter 1" && user_data::shot_name(14) == "Pierce 5");
        CHECK(user_data::attribute_name(user_data::weapon_attribute::paralysis) == "Para");
        CHECK(user_data::shelling_name(0, 1) == "Normal Lv1" && user_data::shelling_name(2, 5) == "Long Lv5");
        CHECK(user_data::coating_name(user_data::coating_kind::close_range) == "Close Range" && user_data::coating_name(user_data::coating_kind::paralysis) == "Para");
        CHECK(user_data::class_name(data_structures::weapon_class::sword_and_shield) == "Sword & Shield");
        CHECK(user_data::class_name(data_structures::weapon_class::bow) == "Bow");
        for (const auto& wrong : std::vector<std::function<std::string()>>{[] { return user_data::reload_name(10); }, [] { return user_data::recoil_name(7); },
                                                                          [] { return user_data::shot_name(15); }, [] { return user_data::shot_name(-1); }}) {
            bool thrown = false;
            try {
                static_cast<void>(wrong());
            }
            catch (const std::out_of_range&) {
                thrown = true;
            }
            CHECK(thrown);
        }
    }

    // every threshold that changes some value of a class is said to; what changes only the damage is in damage_tests.cpp
    void skills_change_only_their_weapons() {
        using enum data_structures::weapon_class;
        const std::vector<user_data::attribute_value> both = {{user_data::weapon_attribute::fire, 20}, {user_data::weapon_attribute::poison, 20}};
        const user_data::weapon_stats blade(dual_blades, 100, 140, 0, 10, both, user_data::weapon_sharpness(2, {80, 110, 220, 320, 380, 430, 450}), std::nullopt, {});
        const user_data::weapon_stats bowgun(heavy_bowgun, 100, 120, 0, 10, {}, std::nullopt, user_data::bowgun_stats(4, 2, {0, 10, 20, 30, 50}), {});
        const user_data::weapon_stats shooting(bow, 100, 120, 0, 10, {{user_data::weapon_attribute::fire, 20}}, std::nullopt, std::nullopt,
                                               {user_data::bow_shot(0, false), user_data::bow_shot(5, false), user_data::bow_shot(10, false), user_data::bow_shot(11, true)});
        for (const user_data::weapon_stats& stats : {blade, bowgun, shooting}) {
            for (int threshold = 0; threshold < 256; threshold++) {
                const user_data::weapon_in_set one = user_data::weapon_with_skills(stats, {threshold}, {});
                CHECK(one.get_plain() == one.get_with_skills() || user_data::changes_weapon(threshold, stats.get_class()));
            }
        }
    }

    void weapons_with_skills_on_real_data(const std::filesystem::path& file) {
        using data_structures::bowgun_state;
        using enum data_structures::bowgun_attachment;
        const user_data::loaded_game game = user_data::loaded_game::load(file);
        const auto with = [&](const std::string& name, const std::set<int>& thresholds, const bowgun_state& state = {}) {
            return user_data::weapon_with_skills(game.weapon_stats_of(game.get_weapons().find(name).value().get_id()), thresholds, state);
        };
        const user_data::weapon_in_set plain = with("Knockout Dragonsword", {});
        CHECK(plain.get_with_skills().get_attack() == 1056 && attribute_line(plain.get_plain()) == "Dragon 540");
        CHECK(sharpness_text(plain.get_with_skills()) == "160 30 20 90 70 30 0" && plain.sharpness_change() == 0);
        const user_data::weapon_in_set sharp = with("Knockout Dragonsword", {29, 77});
        CHECK(sharp.get_with_skills().get_attack() == 1128 && sharpness_text(sharp.get_with_skills()) == "160 30 20 90 70 60 20");
        CHECK(sharp.sharpness_change() == 50 && sharp.top_colour() == 6 && sharp.get_plain() == plain.get_plain());
        const user_data::weapon_in_set blunt = with("Knockout Dragonsword", {30, 80});
        CHECK(blunt.get_with_skills().get_attack() == 1008 && sharpness_text(blunt.get_with_skills()) == "160 30 20 90 50 0 0");
        CHECK(blunt.sharpness_change() == -50 && blunt.top_colour() == 4);
        CHECK(with("Knockout Dragonsword", {209, 76}).get_with_skills().get_attack() == 1152 && with("Knockout Dragonsword", {209, 76}).sharpness_change() == 50);
        CHECK(with("Knockout Dragonsword", {209, 30}).sharpness_change() == 50);
        CHECK(with("Knockout Dragonsword", {163, 165}).get_with_skills() == plain.get_plain());
        CHECK(with("Knockout Dragonsword", {164}).get_with_skills().get_attack() == 1372 && with("Knockout Dragonsword", {164, 211}).get_with_skills().get_attack() == 1372);
        CHECK(sharpness_text(with("Valkyrie Blade", {29}).get_with_skills()) == "80 30 110 80 0 0 0" && with("Valkyrie Blade", {29}).top_colour() == 3);
        CHECK(plain.get_plain().get_defence() == 0 && with("Valkyrie Blade", {}).get_plain().get_defence() == 6);
        CHECK(with("Tigrex Great Katana", {29}).sharpness_change() == 0);
        const auto affinity = [&](const std::string& name, const std::set<int>& thresholds) { return with(name, thresholds).get_with_skills().get_affinity(); };
        CHECK(affinity("Akantor Broadswrd S", {}) == 40 && affinity("Akantor Broadswrd S", {29}) == 45);
        CHECK(affinity("Akantor Broadswrd S", {32}) == 50 && affinity("Akantor Broadswrd S", {35}) == 35);
        CHECK(affinity("Ukanlos Slicer", {29}) == -30);
        CHECK(with("Blango Destructor", {}).get_plain().get_attack() == 864 && attribute_line(with("Blango Destructor", {}).get_plain()) == "Ice 350");
        CHECK(affinity("Blango Destructor", {}) == 15);
        CHECK(attribute_line(with("Melting Wail+", {67, 68}).get_with_skills()) == "Fire 210, Poison 200");
        CHECK(attribute_line(with("Sea God Leviathan", {68}).get_with_skills()) == "Water 440");
        CHECK(with("Bone Shooter", {}).get_plain().get_attack() == 156 && with("Bone Shooter", {}, bowgun_state(0, {power_barrel})).get_plain().get_attack() == 171);
        CHECK(with("Raven Heirloom", {}, bowgun_state(2, {power_barrel})).get_plain().get_attack() == 326);
        const auto handling = [&](const std::set<int>& thresholds) {
            const user_data::weapon_values values = with("Rajang Barrage", thresholds).get_with_skills();
            return std::make_pair(values.get_reload().value(), values.get_recoil().value());
        };
        CHECK(handling({}) == std::make_pair(5, 2) && handling({47, 53}) == std::make_pair(6, 4) && handling({217}) == std::make_pair(5, 1));
        CHECK(with("Hunter's Bow I", {}).get_with_skills().get_shots().size() == 3);
        const std::vector<user_data::bow_shot> four = with("Hunter's Bow I", {170}).get_with_skills().get_shots();
        CHECK(four.size() == 4 && four.back().is_from_skill() && !four.at(2).is_from_skill());
        const auto bonuses = [&](const std::string& name, const std::set<int>& thresholds) { return bonus_line(with(name, thresholds).get_with_skills()); };
        CHECK(bonuses("Hunter's Bow I", {55}) == "10 10 10" && bonuses("Hunter's Bow I", {56}) == "0 0 0" && bonuses("Hunter's Bow I", {210}) == "10 10 10");
        CHECK(with("Hunter's Bow I", {55}).get_with_skills().get_attack() == 96);
        CHECK(bonuses("Blango Fur Bow I", {57}) == "0 30 0" && bonuses("Blango Fur Bow I", {55, 57}) == "10 30 10" && bonuses("Blango Fur Bow I", {210}) == "10 30 10");
        bool thrown = false;
        try {
            static_cast<void>(game.weapon_stats_of(0));
        }
        catch (const std::out_of_range&) {
            thrown = true;
        }
        CHECK(thrown);
    }

    void affinity_from_the_sharpness_of_every_weapon(const std::filesystem::path& file) {
        const user_data::loaded_game game = user_data::loaded_game::load(file);
        std::set<int> added;
        for (const data_structures::weapon& weapon : game.get_weapons().get_weapons()) {
            const user_data::weapon_stats& stats = game.weapon_stats_of(weapon.get_id());
            const auto with = [&](const std::set<int>& thresholds) { return user_data::weapon_with_skills(stats, thresholds, {}); };
            const int more = with({29}).affinity_from_sharpness();
            CHECK(more == with({29}).get_with_skills().get_affinity() - with({}).get_with_skills().get_affinity());
            CHECK(more == with({209}).affinity_from_sharpness());
            CHECK(more == 0 || with({}).get_with_skills().get_affinity() > 0);
            CHECK(with({}).affinity_from_sharpness() == 0 && with({32}).affinity_from_sharpness() == 0 && with({30}).affinity_from_sharpness() == 0);
            // only the part of the sharpness, not of Critical Eye
            const int both = with({29, 32}).affinity_from_sharpness();
            CHECK(both == with({29, 32}).get_with_skills().get_affinity() - with({32}).get_with_skills().get_affinity());
            added.insert(more);
        }
        CHECK(added.contains(0) && added.contains(5));
    }

    void weapon_ways_on_real_data(const std::filesystem::path& file) {
        const user_data::loaded_game game = user_data::loaded_game::load(file);
        const data_structures::weapon_tree& tree = game.get_weapons();
        const auto armor = game.get_armor_costs(false);
        const auto decorations = game.get_decoration_costs();
        const auto row_of = [&](const int id, const user_data::owned_list& owned) {
            return user_data::cost_of_set(cost_set(), id, owned, {}, armor, tree, decorations).value().get_rows().back();
        };
        const auto id_of = [&](const std::string& name) { return tree.find(name).value().get_id(); };
        const user_data::owned_list nothing({}, {}, {}, {});

        const std::vector<user_data::weapon_way> pincer = user_data::weapon_ways(tree, row_of(id_of("Grand Pincer"), nothing), nothing);
        CHECK(pincer.size() == 19);
        std::set<std::string> starts;
        for (const user_data::weapon_way& way : pincer) {
            starts.insert(way.get_start());
        }
        CHECK(starts.size() == 9);
        CHECK(pincer.front().get_start() == "Violet Pincer" && pincer.front().get_path().get_start() == data_structures::step_kind::forge && pincer.front().get_steps() == 1);
        CHECK(pincer.front().get_price() == 200000 && pincer.front().get_through().empty());
        CHECK(std::ranges::any_of(pincer, [](const user_data::weapon_way& way) { return !way.get_through().empty(); }));
        CHECK(pincer.front().count_missing() == static_cast<int>(pincer.front().get_materials().size()) && !pincer.front().get_materials().empty());

        int several = 0;
        for (const data_structures::weapon& weapon : tree.get_weapons()) {
            const user_data::cost_row row = row_of(weapon.get_id(), nothing);
            const std::vector<user_data::weapon_way> ways = user_data::weapon_ways(tree, row, nothing);
            CHECK(ways.size() == row.get_options().size());
            if (ways.empty()) {
                continue;
            }
            several += ways.size() > 1 ? 1 : 0;
            CHECK(ways.front().get_path() == std::get<user_data::weapon_path>(row.get_options().at(row.get_chosen().value()).get_way()));
            CHECK(ways.front().get_materials().size() == row.get_materials().size());
            std::set<std::tuple<std::string, std::string, data_structures::step_kind>> seen;
            std::map<std::pair<std::string, data_structures::step_kind>, int> same;
            bool drawn = false;
            for (const user_data::weapon_way& way : ways) {
                CHECK(seen.emplace(way.get_start(), way.get_through(), way.get_path().get_start()).second);
                same[{way.get_start(), way.get_path().get_start()}]++;
                const bool draw = way.get_path().get_start() == data_structures::step_kind::draw;
                CHECK(draw || !drawn);
                drawn = draw;
            }
            for (const user_data::weapon_way& way : ways) {
                CHECK(way.get_through().empty() == (same.at({way.get_start(), way.get_path().get_start()}) == 1));
            }
        }
        CHECK(several == 793);

        // a weapon on the way starts it for less, the weapon itself leaves nothing to choose
        const user_data::owned_list half({}, {}, {}, {user_data::owned_weapon(false, "Violet Pincer", std::nullopt)});
        const std::vector<user_data::weapon_way> from_half = user_data::weapon_ways(tree, row_of(id_of("Grand Pincer"), half), half);
        CHECK(from_half.size() == 20 && from_half.front().get_path().get_start() == data_structures::step_kind::owned && from_half.front().get_start() == "Violet Pincer");
        const user_data::owned_list whole({}, {}, {}, {user_data::owned_weapon(false, "Grand Pincer", std::nullopt)});
        CHECK(user_data::weapon_ways(tree, row_of(id_of("Grand Pincer"), whole), whole).empty());
    }

    // the state the card counts the attack with is the one the cost of the set leads to
    void bowgun_goal_is_the_target_of_the_cost(const std::filesystem::path& file) {
        using data_structures::bowgun_state;
        using enum data_structures::bowgun_attachment;
        const user_data::loaded_game game = user_data::loaded_game::load(file);
        const data_structures::weapon bone = game.get_weapons().find("Bone Shooter").value();
        const user_data::owned_list owned({}, {}, {}, {user_data::owned_weapon(true, "Bone Shooter", bowgun_state(1, {power_barrel}))});
        CHECK(user_data::bowgun_goal(bone, nobody_owns, {}) == bowgun_state(4, {}));
        CHECK(user_data::bowgun_goal(bone, owned, {}) == bowgun_state(4, {power_barrel}));
        const user_data::cost_choices picked = user_data::cost_choices().with_bowgun_target(bone.get_id(), bowgun_state(2, {shield}));
        CHECK(user_data::bowgun_goal(bone, owned, picked) == bowgun_state(2, {shield}));
        // a target below the copy of the hunter cannot be reached
        const user_data::cost_choices lower = user_data::cost_choices().with_bowgun_target(bone.get_id(), bowgun_state(0, {}));
        CHECK(user_data::bowgun_goal(bone, owned, lower) == bowgun_state(4, {power_barrel}));
        for (const user_data::cost_choices& choices : {user_data::cost_choices(), picked, lower}) {
            const user_data::cost_row row =
                user_data::cost_of_set(cost_set(), bone.get_id(), owned, choices, game.get_armor_costs(false), game.get_weapons(), game.get_decoration_costs()).value().get_rows().back();
            CHECK(row.get_refit() && row.get_refit()->get_to() == user_data::bowgun_goal(bone, owned, choices));
        }
        CHECK(user_data::bowgun_goal(game.get_weapons().find("Valkyrie Blade").value(), owned, {}) == bowgun_state());
    }

    void overview_names_penalties_and_extras() {
        const auto skills = card_skills();
        data_structures::armor_set set(card_piece(1, 1, 0, {{2, 10}}), card_piece(2, 2, 0, {{3, 10}}), card_piece(3, 3, 0, {{4, -10}}), card_piece(4, 4, 0, {}),
                                       card_piece(5, 5, 0, {}), 0, 1);
        set.finalize(skills, {});
        const user_data::set_overview overview = user_data::overview_of(set, {"Guts"});
        CHECK(overview.get_defence() == set.get_final_defence());
        CHECK(overview.get_wanted() == std::vector<std::string>({"Guts"}));
        CHECK(overview.get_penalties() == std::vector<std::string>({"Bad Luck"}));
        CHECK(overview.get_extras() == std::vector<std::string>({"Attack Up (Small)"}));
        CHECK(!overview.has_torso_inc());
        CHECK(overview.get_decoration_count() == 0);
    }

    void free_slots_by_size() {
        const std::array<int, 6> left = {0, 1, 2, 3, 4, 0};
        CHECK((user_data::free_by_size(left, user_data::decoration_placement::EVERY_CONTAINER) == std::array<int, 4>{2, 1, 1, 2}));
        const std::array<std::size_t, 2> some = {1, 4};
        CHECK((user_data::free_by_size(left, some) == std::array<int, 4>{0, 1, 0, 1}));
    }

    user_data::search_conditions session_conditions() {
        return {std::vector<std::string>{"Guts"}, true, true, 0, "", data_structures::exclusions(), 1000, 100};
    }

    data_structures::armor_set session_set(const int helmet) {
        return {card_piece(helmet, 1, 3, {}), card_piece(2, 2, 1, {}), card_piece(3, 3, 0, {}), card_piece(4, 4, 0, {}), card_piece(5, 5, 0, {}), 0, 1};
    }

    std::shared_ptr<const search_logic::search_result> session_result(const bool complete) {
        return std::make_shared<const search_logic::search_result>(std::vector<data_structures::armor_set>{session_set(1)}, 1, complete);
    }

    void session_starts_idle() {
        const user_data::search_session session;
        CHECK(session.idle());
        CHECK(!session.busy());
        CHECK(!session.can_save());
        CHECK(session.can_start(true));
        CHECK(!session.can_start(false));
        CHECK(session.get_book() == nullptr);
        CHECK(!session.get_shown_conditions().has_value());
    }

    void import_blocks_the_start() {
        user_data::search_session session;
        session.begin_import();
        CHECK(session.is_importing());
        CHECK(!session.can_start(true));
        session.finish_import();
        CHECK(session.idle());
        CHECK(session.can_start(true));
    }

    void complete_search_can_be_saved_once() {
        user_data::search_session session;
        session.begin_search(session_conditions());
        CHECK(session.busy());
        CHECK(session.is_searching());
        CHECK(!session.can_save());
        CHECK(session.get_shown_conditions() == session_conditions());
        session.finish_search(session_result(true));
        CHECK(!session.busy());
        CHECK(session.can_save());
        CHECK(session.get_shown_result() != nullptr);
        session.saved();
        CHECK(!session.can_save());
    }

    void stopped_or_failed_search_cannot_be_saved() {
        user_data::search_session stopped;
        stopped.begin_search(session_conditions());
        stopped.finish_search(session_result(false));
        CHECK(!stopped.can_save());
        user_data::search_session failed;
        failed.begin_search(session_conditions());
        failed.finish_search(nullptr);
        CHECK(!failed.can_save());
        CHECK(!failed.is_searching());
    }

    void failed_search_keeps_live_sets() {
        user_data::search_session session;
        session.begin_search(session_conditions());
        const std::vector<data_structures::armor_set> live = {session_set(1), session_set(6)};
        CHECK(session.take_live(live));
        CHECK(!session.take_live(live));
        CHECK(session.take_live({session_set(6)}));
        CHECK(session.take_live(live));
        session.finish_search(nullptr);
        CHECK(session.get_shown_result() == nullptr);
        CHECK(session.get_shown_sets().size() == 2);
        session.finish_search(session_result(true));
        CHECK(session.get_shown_sets().empty());
    }

    void extra_run_keeps_can_save() {
        user_data::search_session session;
        session.begin_search(session_conditions());
        session.finish_search(session_result(true));
        session.begin_extra(session_conditions(), made_up_book());
        CHECK(session.is_extra_searching());
        CHECK(!session.can_save());
        session.finish_extra(nullptr, nullptr);
        CHECK(session.can_save());
    }

    void first_round_finishes_only_complete_with_base_sets() {
        const auto after_first_round = [](const user_data::extra_result* result) {
            user_data::search_session session;
            session.begin_extra(session_conditions(), made_up_book());
            user_data::extra_progress done;
            session.finish_extra(&done, result);
            return session.can_extend(true);
        };
        const user_data::extra_result complete({}, {}, true, true);
        const user_data::extra_result stopped({}, {}, true, false);
        const user_data::extra_result no_base({}, {}, false, true);
        CHECK(after_first_round(&complete));
        CHECK(!after_first_round(&stopped));
        CHECK(!after_first_round(&no_base));
        CHECK(!after_first_round(nullptr));
        user_data::search_session session;
        session.begin_extra(session_conditions(), made_up_book());
        user_data::extra_progress done;
        done.candidate_done({"A1", "B"}, std::nullopt);
        session.finish_extra(&done, &stopped);
        // a stopped round still records what it searched
        CHECK(!made_up_book().next_round({"A1"}).empty());
        CHECK(session.get_book()->next_round({"A1"}).size() + 1 == made_up_book().next_round({"A1"}).size());
        CHECK(!session.can_extend(true));
        CHECK(!session.can_extend(false));
    }

    void failed_round_still_records() {
        user_data::search_session session;
        session.begin_extra(session_conditions(), made_up_book());
        user_data::extra_progress done;
        done.candidate_done({"A1", "B"}, std::nullopt);
        session.finish_extra(&done, nullptr);
        CHECK(session.get_book()->next_round({"A1"}).size() + 1 == made_up_book().next_round({"A1"}).size());
        CHECK(!session.is_extra_searching());
    }

    void round_for_all_waits() {
        user_data::search_session without_book;
        CHECK(!without_book.begin_round_for_all().has_value());
        user_data::search_session session;
        session.begin_extra(session_conditions(), made_up_book());
        CHECK(!session.begin_round_for_all().has_value());
        const user_data::extra_result complete({}, {}, true, true);
        user_data::extra_progress done;
        session.finish_extra(&done, &complete);
        const std::vector<std::vector<std::string>> expected = session.get_book()->next_round_for_all();
        CHECK(session.begin_round_for_all() == expected);
    }

    void branches_told_once_per_run() {
        user_data::search_session session;
        session.begin_search(session_conditions());
        CHECK(!session.tell_branches(0));
        CHECK(session.tell_branches(5));
        CHECK(!session.tell_branches(5));
        CHECK(session.tell_branches(7));
        session.finish_search(nullptr);
        session.begin_search(session_conditions());
        CHECK(session.tell_branches(7));
    }

    void opened_form_is_remembered() {
        user_data::search_session session;
        CHECK(!session.is_opened_form(session_conditions()));
        session.remember_opened(session_conditions());
        CHECK(session.is_opened_form(session_conditions()));
        session.forget_opened();
        CHECK(!session.is_opened_form(session_conditions()));
    }

    void placement_fills_the_big_slots_first_when_needed() {
        const std::map<int, data_structures::decoration> lookup = {{7, data_structures::decoration(7, "Two", 2)}, {8, data_structures::decoration(8, "One", 1)}};
        data_structures::armor_set set(card_piece(1, 1, 3, {}), card_piece(2, 2, 1, {}), card_piece(3, 3, 0, {}), card_piece(4, 4, 0, {}), card_piece(5, 5, 0, {}), 0, 1);
        set.set_equipped_decorations({{7, 1}, {8, 2}});
        const user_data::decoration_placement placement = user_data::place_decorations(set, lookup);
        CHECK(fits(set, lookup, placement));
        CHECK(placement.get_containers().at(1) == std::vector<int>({8}));
    }

    // after a data update a set can hold more jewels than slots, nineteen different jewels in eighteen slots have about 10^11 orders to try
    void placement_gives_up_when_the_jewels_do_not_fit() {
        std::map<int, data_structures::decoration> lookup;
        std::map<int, int> jewels;
        for (int id = 10; id < 29; id++) {
            lookup.emplace(id, data_structures::decoration(id, "Jewel " + std::to_string(id), 1));
            jewels.emplace(id, 1);
        }
        data_structures::armor_set set(card_piece(1, 1, 3, {}), card_piece(2, 2, 3, {}), card_piece(3, 3, 3, {}), card_piece(4, 4, 3, {}), card_piece(5, 5, 3, {}), 3, 1);
        set.set_equipped_decorations(jewels);
        const auto start = std::chrono::steady_clock::now();
        const user_data::decoration_placement placement = user_data::place_decorations(set, lookup);
        const auto took = std::chrono::steady_clock::now() - start;
        CHECK(!placement.is_complete());
        CHECK(took < std::chrono::milliseconds(100));
    }

    // a saved set keeps its free slots, after a data update they can be out of reach, and every order of seventeen jewels would be tried for them
    void placement_gives_up_on_free_slots_out_of_reach() {
        std::map<int, data_structures::decoration> lookup;
        std::map<int, int> jewels;
        for (int id = 10; id < 27; id++) {
            lookup.emplace(id, data_structures::decoration(id, "Jewel " + std::to_string(id), 1));
            jewels.emplace(id, 1);
        }
        data_structures::armor_set set(card_piece(1, 1, 3, {}), card_piece(2, 2, 3, {}), card_piece(3, 3, 3, {}), card_piece(4, 4, 3, {}), card_piece(5, 5, 3, {}), 3, 1);
        set.set_equipped_decorations(jewels);
        set.set_free_1_slots(5);
        const auto start = std::chrono::steady_clock::now();
        const user_data::decoration_placement placement = user_data::place_decorations(set, lookup);
        const auto took = std::chrono::steady_clock::now() - start;
        CHECK(placement.is_complete());
        CHECK(took < std::chrono::milliseconds(100));
    }

    // Torso Inc on the gauntlets: the plate's slots hold only the plate's own jewels, the rest goes elsewhere
    data_structures::armor_set torso_inc_set() {
        data_structures::armor_set set(card_piece(1, 1, 1, {}), card_piece(2, 2, 2, {}), card_piece(3, 3, 0, {{1, 1}}), card_piece(4, 4, 0, {}), card_piece(5, 5, 0, {}), 1, 1);
        set.set_equipped_decorations({{8, 2}});
        set.set_plate_decorations({{8, 2}});
        return set;
    }

    void plate_jewels_stay_in_the_plate() {
        const std::map<int, data_structures::decoration> lookup = {{8, data_structures::decoration(8, "One", 1)}};
        const data_structures::armor_set set = torso_inc_set();
        CHECK(set.has_torso_inc() && set.get_torso_inc_factor() == 2);
        const user_data::decoration_placement placement = user_data::place_decorations(set, lookup);
        CHECK(fits(set, lookup, placement));
        CHECK(placement.get_containers().at(1) == std::vector<int>({8, 8}));
        CHECK(placement.get_containers().at(0) == std::vector<int>({8}) && placement.get_containers().at(5) == std::vector<int>({8}));
    }

    void torso_inc_counts_each_jewel_once() {
        const data_structures::armor_set set = torso_inc_set();
        const user_data::set_overview overview = user_data::overview_of(set, {});
        CHECK(overview.has_torso_inc());
        CHECK(overview.get_decoration_count() == 4);
    }

    // half of the reference sets have Torso Inc with jewels in the plate
    // the piercings of the training quests have no recipe and a price of 0, the four given as rewards have a price
    void default_excluded_pieces_are_the_training_piercings(const std::filesystem::path& file) {
        const user_data::loaded_game game = user_data::loaded_game::load(file);
        CHECK(user_data::choices_of(game).get_default_excluded_pieces() ==
              std::vector<std::string>({"Blast Piercing", "Demon Edge Piercing", "Echo Piercing", "Kirin Piercing", "Piercing of Fate", "Piercing of Mastery", "Piercing of Might",
                                        "Piercing of Pursuit", "Piercing of Rage", "Silence Piercing"}));
    }

    void every_reference_set_is_placed(const std::filesystem::path& file) {
        const user_data::loaded_game game = user_data::loaded_game::load(file);
        const user_data::search_conditions conditions(reference_thresholds, false, true, 3, "", data_structures::exclusions(), 1000, 100);
        user_data::live_results live(100);
        const search_logic::search_result result = user_data::run_search(conditions, game, live);
        int placed = 0;
        int with_plate_jewels = 0;
        for (const data_structures::armor_set& set : result.get_sets()) {
            placed += fits(set, game.get_decoration_lookup(), user_data::place_decorations(set, game.get_decoration_lookup())) ? 1 : 0;
            with_plate_jewels += set.has_torso_inc() && !set.get_plate_decorations().empty() ? 1 : 0;
        }
        CHECK(placed == 100);
        CHECK(with_plate_jewels > 0);
    }

    // three searches of 200 sets each, blademaster and gunner, every weapon slot count
    std::vector<user_data::search_conditions> placement_searches() {
        return {{reference_thresholds, false, true, 3, "", data_structures::exclusions(), 1000, 200},
                {{"Attack Up (Large)", "Guts"}, true, true, 1, "", data_structures::exclusions(), 1000, 200},
                {{"Evasion +2", "Sharpness +1"}, true, true, 2, "", data_structures::exclusions(), 1000, 200}};
    }

    // the card shows the room the placement leaves, it must be the room the searcher counted (to_string prints it)
    void placement_leaves_the_searchers_free_slots(const std::filesystem::path& file) {
        const user_data::loaded_game game = user_data::loaded_game::load(file);
        int sets = 0;
        int same = 0;
        for (const user_data::search_conditions& conditions : placement_searches()) {
            user_data::live_results live(200);
            for (const data_structures::armor_set& set : user_data::run_search(conditions, game, live).get_sets()) {
                const user_data::decoration_placement placement = user_data::place_decorations(set, game.get_decoration_lookup());
                std::array<int, 4> by_size = {0, 0, 0, 0};
                for (std::size_t container = 0; container < 6; container++) {
                    const bool plate_apart = set.has_torso_inc() && container == 1;
                    by_size.at(std::clamp(placement.get_free_room().at(container), 0, 3)) += plate_apart ? 0 : 1;
                }
                const int plate_room = set.has_torso_inc() ? placement.get_free_room().at(1) : 0;
                sets++;
                same += fits(set, game.get_decoration_lookup(), placement) && by_size.at(1) == set.get_free_1_slots() && by_size.at(2) == set.get_free_2_slots() &&
                    by_size.at(3) == set.get_free_3_slots() && plate_room == (set.has_torso_inc() ? set.get_free_plate_slots() : 0) ? 1 : 0;
            }
        }
        CHECK(sets == 600);
        CHECK(same == sets);
    }

    // PASS_STEPS must never decide a real set: the as_searched pass places each one far below the bound
    void placement_stays_far_below_its_step_bound(const std::filesystem::path& file) {
        const user_data::loaded_game game = user_data::loaded_game::load(file);
        int sets = 0;
        int as_searched = 0;
        std::size_t most_steps = 0;
        for (const user_data::search_conditions& conditions : placement_searches()) {
            user_data::live_results live(200);
            for (const data_structures::armor_set& set : user_data::run_search(conditions, game, live).get_sets()) {
                const user_data::decoration_placement placement = user_data::place_decorations(set, game.get_decoration_lookup());
                sets++;
                as_searched += placement.is_as_searched() ? 1 : 0;
                most_steps = std::max(most_steps, placement.get_steps_used());
            }
        }
        std::cout << "most placement steps: " << most_steps << " of " << user_data::decoration_placement::PASS_STEPS << "\n";
        CHECK(sets == 600);
        CHECK(as_searched == sets);
        CHECK(most_steps <= user_data::decoration_placement::PASS_STEPS / 10);
    }

    // the same names under other ids: the second import of a newer game version numbers everything anew
    data_structures::game_data make_named_data(const int offset, const bool reversed) {
        const int torso_inc = 1 + offset;
        const int attack = 2 + offset;
        const int guard = 3 + offset;
        std::map<int, data_structures::skill_with_thresholds> skills;
        skills.emplace(torso_inc, data_structures::skill_with_thresholds(torso_inc, data_structures::skill_names::TORSO_INC));
        skills.emplace(attack, data_structures::skill_with_thresholds(attack, "Attack", {data_structures::skill_threshold(attack, 10 + offset, "Attack Up (Small)", 10)}));
        skills.emplace(guard, data_structures::skill_with_thresholds(guard, "Guard", {data_structures::skill_threshold(guard, 11 + offset, "Guard +15", 10)}));
        // the second import also turns the order of the decoration ids around
        std::vector<data_structures::decoration> decorations = {
            data_structures::decoration((reversed ? 21 : 20) + offset, "Attack Jewel", 1, {{attack, 2}}),
            data_structures::decoration((reversed ? 20 : 21) + offset, "Guard Jewel", 1, {{guard, 1}}),
        };
        const std::vector<std::tuple<int, std::string, int, std::map<int, int>>> pieces = {
            {1, "Helm A", 1, {{attack, 3}}}, {2, "Mail A", 2, {{attack, 2}}}, {3, "Vambraces A", 0, {{torso_inc, 1}}}, {4, "Coil A", 1, {}}, {5, "Greaves A", 0, {{guard, 5}}},
        };
        std::vector<data_structures::armor_piece_record> records;
        for (const auto& [type, name, slots, piece_skills] : pieces) {
            const auto piece = std::make_shared<data_structures::armor_piece>(30 + type + offset, type, name, 10, 0, 0, 0, 0, 0, slots, piece_skills);
            records.emplace_back(piece, true, true, true, true, 1);
        }
        if (reversed) {
            std::ranges::reverse(records);
            std::ranges::reverse(decorations);
        }
        return {records, decorations, skills};
    }

    std::map<int, data_structures::decoration> lookup_of(const data_structures::game_data& data) {
        std::map<int, data_structures::decoration> lookup;
        for (const data_structures::decoration& one : data.get_decorations()) {
            lookup.emplace(one.get_id(), one);
        }
        return lookup;
    }

    std::shared_ptr<const data_structures::armor_piece> named_piece(const data_structures::game_data& data, const std::string& name) {
        for (const data_structures::armor_piece_record& record : data.get_armor_pieces()) {
            if (record.get_piece()->get_name() == name) {
                return record.get_piece();
            }
        }
        return nullptr;
    }

    int named_decoration(const data_structures::game_data& data, const std::string& name) {
        for (const data_structures::decoration& one : data.get_decorations()) {
            if (one.get_name() == name) {
                return one.get_id();
            }
        }
        return -1;
    }

    // Attack Jewels in the helmet and the waist, two more on the plate that Torso Inc doubles
    data_structures::armor_set make_named_set(const data_structures::game_data& data, const int offset) {
        data_structures::armor_set set(named_piece(data, "Helm A"), named_piece(data, "Mail A"), named_piece(data, "Vambraces A"), named_piece(data, "Coil A"),
                                       named_piece(data, "Greaves A"), 0, 1 + offset);
        set.set_equipped_decorations({{named_decoration(data, "Attack Jewel"), 2}});
        set.set_plate_decorations({{named_decoration(data, "Attack Jewel"), 2}});
        set.set_free_1_slots(0);
        set.set_free_2_slots(0);
        set.set_free_3_slots(0);
        set.set_free_plate_slots(0);
        set.finalize(data.get_skills(), lookup_of(data));
        return set;
    }

    const data_structures::recipe_book no_items({}, {}, {});
    const data_structures::weapon_tree no_weapons({}, {}, {}, {});

    void test_names_survive_new_ids() {
        const data_structures::game_data first = make_named_data(0, false);
        const data_structures::game_data second = make_named_data(100, true);
        const data_structures::armor_set original = make_named_set(first, 0);
        CHECK(!original.get_reached_thresholds().empty());

        const user_data::saved_set saved = user_data::saved_set_of(original, first);
        CHECK(saved.get_pieces() == (std::array<std::string, 5>{"Helm A", "Mail A", "Vambraces A", "Coil A", "Greaves A"}));
        CHECK(saved.get_equipped_decorations() == (std::vector<user_data::saved_set::decoration_count>{{"Attack Jewel", 2}}));
        CHECK(saved.get_plate_decorations() == (std::vector<user_data::saved_set::decoration_count>{{"Attack Jewel", 2}}));

        user_data::saved_searches store = user_data::saved_searches::open(fresh_directory("new-ids") / "user-data.sqlite3");
        const user_data::search_conditions conditions({"Attack Up (Small)"}, true, true, 0, "", data_structures::exclusions(), 1000, 100);
        const user_data::saved_search loaded = store.load(store.save("2026-11-09T13:00:00Z", "Test", conditions, {saved})).value();
        const user_data::resolved_search resolved = user_data::resolve(loaded, second, no_items, no_weapons);
        CHECK(resolved.get_missing().empty());
        CHECK(resolved.get_sets().size() == 1 && resolved.get_sets().at(0).has_value());
        if (resolved.get_sets().size() == 1 && resolved.get_sets().at(0).has_value()) {
            const data_structures::armor_set& again = resolved.get_sets().at(0).value();
            CHECK(again.get_helmet()->get_id() == 131 && again.get_plate()->get_name() == "Mail A");
            CHECK(again.get_plate_decorations() == (std::map<int, int>{{121, 2}}));
            CHECK(again.get_equipped_decorations() == (std::map<int, int>{{121, 2}}));
            CHECK(again.to_string(lookup_of(second)) == original.to_string(lookup_of(first)));
        }
    }

    // the decorations of a saved set follow their names, so the same set saved from both imports is the same
    void test_saved_decorations_follow_the_names() {
        const data_structures::game_data first = make_named_data(0, false);
        const data_structures::game_data second = make_named_data(100, true);
        std::vector<user_data::saved_set> saved;
        for (const auto& [data, offset] : {std::pair{&first, 0}, std::pair{&second, 100}}) {
            data_structures::armor_set set = make_named_set(*data, offset);
            set.set_equipped_decorations({{named_decoration(*data, "Guard Jewel"), 1}, {named_decoration(*data, "Attack Jewel"), 1}});
            saved.push_back(user_data::saved_set_of(set, *data));
        }
        const std::vector<user_data::saved_set::decoration_count> expected = {{"Attack Jewel", 1}, {"Guard Jewel", 1}};
        CHECK(saved.at(0).get_equipped_decorations() == expected);
        CHECK(saved.at(1).get_equipped_decorations() == expected);
    }

    void test_missing_names_are_reported() {
        const data_structures::game_data data = make_named_data(0, false);
        const user_data::saved_set known = user_data::saved_set_of(make_named_set(data, 0), data);
        std::array<std::string, 5> other_pieces = known.get_pieces();
        other_pieces.at(0) = "Missing Helm";
        const user_data::saved_set unknown(other_pieces, 0, known.get_equipped_decorations(), known.get_plate_decorations(), 0, 0, 0, 0, known.get_reached_thresholds());
        const user_data::search_conditions conditions({"Attack Up (Small)", "Unknown Skill +1"}, true, true, 0, "Ghost Sword",
                                                      data_structures::exclusions({}, {}, {"Unobtainium"}, 1, 10), 1000, 100);
        const user_data::saved_search search(1, "2026-11-09T14:00:00Z", "Test", conditions, {known, unknown});
        std::optional<user_data::resolved_search> resolved;
        CHECK(!throws([&] { resolved = user_data::resolve(search, data, no_items, no_weapons); }));
        if (!resolved.has_value()) {
            return;
        }
        const std::vector<user_data::missing_name> expected = {
            {"skill threshold", "Unknown Skill +1"}, {"item", "Unobtainium"}, {"weapon", "Ghost Sword"}, {"armor piece", "Missing Helm"},
        };
        CHECK(resolved->get_missing() == expected);
        CHECK(resolved->get_sets().size() == 2 && resolved->get_sets().at(0).has_value() && !resolved->get_sets().at(1).has_value());
    }

    void branches_are_named_by_their_thresholds(const std::filesystem::path& file) {
        const user_data::loaded_game game = user_data::loaded_game::load(file);
        const user_data::condition_group tree("", std::nullopt, true, {{"Attack Up (Medium)"}},
                                              {{"Sharpening", 1, true, {{"Sharpness +1"}, {"Sharp Sword"}, {"Sharpening Skl Inc"}}, {}}});
        const std::vector<std::vector<std::string>> thresholds = user_data::branch_thresholds(tree, game.get_data());
        CHECK(thresholds.size() == 3);
        for (const std::vector<std::string>& branch : thresholds) {
            CHECK(branch.size() == 2 && std::ranges::contains(branch, std::string("Attack Up (Medium)")));
        }
        CHECK(user_data::branch_names(tree, game.get_data()) ==
              std::vector<std::string>({"Sharpness +1", "Sharp Sword", "Sharpening Skl Inc"}));
        CHECK(user_data::branch_names(user_data::condition_group::all_of({"Guts"}), game.get_data()) == std::vector<std::string>({""}));
        // the player's case: every branch names its thresholds in the order of the form, also of nested groups
        const user_data::condition_group two("", std::nullopt, true, {},
                                             {{"sharpness", 1, true, {{"Sharp Sword"}, {"Sharpening Skl Inc"}, {"Sharpness +1"}}, {}},
                                              {"attack", 1, true, {{"Attack Up (Large)"}, {"Reckless Abandon+3"}, {"Element Attack Up", false}}, {}}});
        CHECK(user_data::branch_names(two, game.get_data()) ==
              std::vector<std::string>({"Sharp Sword, Attack Up (Large)", "Sharp Sword, Reckless Abandon+3", "Sharpening Skl Inc, Attack Up (Large)",
                                        "Sharpening Skl Inc, Reckless Abandon+3", "Sharpness +1, Attack Up (Large)", "Sharpness +1, Reckless Abandon+3"}));
        const user_data::condition_group nested("", std::nullopt, true, {},
                                                {{"a", 1, true, {{"Focus"}}, {{"b", std::nullopt, true, {{"Sharpness +1"}, {"Earplug"}}, {}}}}, {"c", 1, true, {{"Guts"}, {"Sharp Sword"}}, {}}});
        CHECK(user_data::branch_names(nested, game.get_data()) ==
              std::vector<std::string>({"Focus, Guts", "Focus, Sharp Sword", "Sharpness +1, Earplug, Guts", "Sharpness +1, Earplug, Sharp Sword"}));
        // a threshold of two groups is named once
        const user_data::condition_group twice("", std::nullopt, true, {}, {{"a", 1, true, {{"Focus"}}, {}}, {"b", 1, true, {{"Focus"}}, {}}});
        CHECK(user_data::branch_names(twice, game.get_data()) == std::vector<std::string>({"Focus"}));
    }

    void conditions_keep_the_tree() {
        const user_data::search_conditions tree(sample_tree(), true, true, 0, "", data_structures::exclusions(), 1000, 100);
        const user_data::search_conditions flat({"Guts", "Focus"}, true, true, 0, "", data_structures::exclusions(), 1000, 100);
        CHECK(tree.get_condition() == sample_tree());
        CHECK(!(tree == flat));
        CHECK(flat.get_condition() == user_data::condition_group::all_of({"Guts", "Focus"}));
        CHECK(tree.suggested_name() == user_data::condition_text(sample_tree()));
        CHECK(tree.wanted_thresholds() == std::vector<std::string>({"Guts", "Focus"}));
    }

    void resolve_reports_a_missing_leaf_of_a_group() {
        const data_structures::game_data data = make_named_data(0, false);
        const user_data::condition_group tree("", std::nullopt, true, {{"Attack Up (Small)"}}, {{"", 1, false, {{"No Such Skill"}}, {}}});
        const user_data::search_conditions conditions(tree, true, true, 0, "", data_structures::exclusions(), 1000, 100);
        const user_data::saved_search search(1, "2026-11-15T14:00:00Z", "Test", conditions, {});
        const user_data::resolved_search resolved = user_data::resolve(search, data, no_items, no_weapons);
        CHECK(resolved.get_missing() == std::vector<user_data::missing_name>({{"skill threshold", "No Such Skill"}}));
    }

    // a four skill gunner search, saved and loaded against the real game data
    void test_reference_search_round_trip(const std::filesystem::path& file) {
        const common::sqlite_database database = common::sqlite_database::open_read_only(file);
        const data_structures::game_data data = db::controller::load_game_data(database);
        const data_structures::recipe_book recipes = db::controller::load_recipe_book(database);
        const data_structures::weapon_tree weapons = db::controller::load_weapon_tree(database, db::controller::highest_felyne_stage);
        const std::vector<std::string> thresholds = {"Guts", "Abnormal Sts Atk Up", "Focus", "Bullet Limit"};
        search_logic::console_listener listener(std::cout);
        const search_logic::search_result result = search_logic::search::find_solutions(
            data,
            search_logic::search_request(search_logic::threshold_group::all_of(thresholds), search_logic::hunter_class::gunner, search_logic::hunter_sex::male)
                .with_weapon_decoration_slots(3),
            0, listener);
        CHECK(result.get_sets().size() == 100);
        std::vector<user_data::saved_set> sets;
        for (const data_structures::armor_set& set : result.get_sets()) {
            sets.push_back(user_data::saved_set_of(set, data));
        }
        user_data::saved_searches store = user_data::saved_searches::open(fresh_directory("reference") / "user-data.sqlite3");
        const user_data::search_conditions conditions(thresholds, false, true, 3, "", data_structures::exclusions(), 1000, 100);
        const user_data::resolved_search resolved = user_data::resolve(store.load(store.save("2026-11-09T15:00:00Z", "Test", conditions, sets)).value(), data, recipes, weapons);
        CHECK(resolved.get_missing().empty());
        CHECK(resolved.get_sets().size() == result.get_sets().size());
        const std::map<int, data_structures::decoration> lookup = lookup_of(data);
        int same = 0;
        for (size_t index = 0; index < resolved.get_sets().size() && index < result.get_sets().size(); index++) {
            same += resolved.get_sets().at(index).has_value() && resolved.get_sets().at(index)->to_string(lookup) == result.get_sets().at(index).to_string(lookup) ? 1 : 0;
        }
        CHECK(same == static_cast<int>(result.get_sets().size()));
    }
    // the structure setsmith-import writes, without rows
    void write_empty_game_data(const std::filesystem::path& file, const int version) {
        common::sqlite_database database = common::sqlite_database::create_new(file);
        for (const std::string& statement : output::create_statements()) {
            database.execute(statement);
        }
        database.execute("PRAGMA user_version = " + std::to_string(version));
    }

    void test_inspect_states() {
        const std::filesystem::path directory = fresh_directory("inspect");
        CHECK(game_data_status::inspect(directory / "none.sqlite3").get_state() == game_data_status::game_data_state::missing);

        std::ofstream(directory / "garbage.sqlite3") << "not a database";
        const game_data_status::game_data_summary garbage = game_data_status::inspect(directory / "garbage.sqlite3");
        CHECK(garbage.get_state() == game_data_status::game_data_state::unreadable);
        CHECK(garbage.get_problem().has_value() && garbage.get_problem()->get_kind() == notices::problem_kind::game_data_damaged);

        // a file cut to nothing opens as an empty SQLite database, it is unreadable all the same
        std::ofstream(directory / "zero.sqlite3").close();
        const game_data_status::game_data_summary zero = game_data_status::inspect(directory / "zero.sqlite3");
        CHECK(zero.get_state() == game_data_status::game_data_state::unreadable);
        CHECK(zero.get_problem() == std::optional(notices::problem(notices::problem_kind::game_data_cannot_read, true, "the file holds no game data")));

        write_empty_game_data(directory / "other.sqlite3", 2);
        const game_data_status::game_data_summary other = game_data_status::inspect(directory / "other.sqlite3");
        CHECK(other.get_state() == game_data_status::game_data_state::other_schema);
        CHECK(other.get_schema_version() == 2);

        // version 4 has no save keys, the window asks for a new import
        write_empty_game_data(directory / "four.sqlite3", 4);
        CHECK(game_data_status::inspect(directory / "four.sqlite3").get_state() == game_data_status::game_data_state::other_schema);

        // version 6 has no sharpness and attributes
        write_empty_game_data(directory / "six.sqlite3", 6);
        CHECK(game_data_status::inspect(directory / "six.sqlite3").get_state() == game_data_status::game_data_state::other_schema);

        write_empty_game_data(directory / "empty.sqlite3", common::SCHEMA_VERSION);
        const game_data_status::game_data_summary empty = game_data_status::inspect(directory / "empty.sqlite3");
        CHECK(empty.get_state() == game_data_status::game_data_state::ready);
        CHECK(empty.get_schema_version() == common::SCHEMA_VERSION);
        CHECK(empty.get_armor_pieces() == 0 && empty.get_decorations() == 0 && empty.get_weapons() == 0 && empty.get_skills() == 0);
        // the file is closed again, so an import may replace it at once
        std::filesystem::rename(directory / "empty.sqlite3", directory / "moved.sqlite3");
        CHECK(std::filesystem::exists(directory / "moved.sqlite3"));
    }

    int count_all(const std::filesystem::path& file, const std::string& table) {
        const common::sqlite_database database = common::sqlite_database::open_read_only(file);
        common::sqlite_statement query = database.prepare("SELECT COUNT(*) FROM " + table);
        return query.step() ? query.column_int(0) : -1;
    }

    void test_inspect_real_game_data(const std::filesystem::path& file) {
        const game_data_status::game_data_summary real = game_data_status::inspect(file);
        CHECK(real.get_state() == game_data_status::game_data_state::ready);
        CHECK(real.get_armor_pieces() == count_all(file, "ARMOR_PIECES") && real.get_armor_pieces() > 0);
        CHECK(real.get_decorations() == count_all(file, "DECORATIONS") && real.get_decorations() > 0);
        CHECK(real.get_weapons() == count_all(file, "WEAPON") && real.get_weapons() > 0);
        CHECK(real.get_skills() == count_all(file, "SKILLS") && real.get_skills() > 0);
    }

    std::vector<std::string> extra_names(const user_data::extra_result& result) {
        std::vector<std::string> names;
        for (const user_data::extra_combination& found : result.get_found()) {
            names.push_back(found.get_skills().front());
        }
        return names;
    }

    user_data::search_conditions one_threshold(const data_structures::exclusions& excluded = data_structures::exclusions()) {
        return {{"Attack Up (Large)"}, true, true, 0, "", excluded, 1000, 100};
    }

    // with the threshold added at the end, the way setsmith-search --extra-skills does it
    user_data::search_conditions with_threshold(const user_data::search_conditions& conditions, const std::string& threshold) {
        std::vector<std::string> thresholds = conditions.wanted_thresholds();
        thresholds.push_back(threshold);
        return {thresholds, conditions.is_blademaster(), conditions.is_male(), conditions.get_weapon_decoration_slots(), conditions.get_weapon_name(),
                conditions.get_excluded(), conditions.get_max_negative_thresholds(), conditions.get_max_solutions()};
    }

    // stops at the first unit or at the count of branches, the tests need only what comes before the work
    class stopping_results : public user_data::live_results {
    public:
        stopping_results() : live_results(1) {
        }

        void many_branches(const std::size_t count) override {
            live_results::many_branches(count);
            request_stop();
        }

        void unit_done(const std::size_t done_units, const std::size_t units) override {
            live_results::unit_done(done_units, units);
            request_stop();
        }
    };

    // groups of one of three thresholds, every threshold of its own skill
    user_data::search_conditions one_of_three_groups(const data_structures::game_data& data, const std::size_t groups) {
        std::vector<std::string> names;
        std::set<int> skills;
        for (const data_structures::skill_threshold& threshold : data.thresholds_of_names(data.positive_thresholds_except({}))) {
            if (names.size() < 3 * groups && skills.insert(threshold.get_skill_id()).second) {
                names.push_back(threshold.get_name());
            }
        }
        std::vector<user_data::condition_group> subgroups;
        for (std::size_t group = 0; group < groups; group++) {
            subgroups.emplace_back("", 1, true, std::vector<user_data::condition_leaf>{{names.at(3 * group)}, {names.at(3 * group + 1)}, {names.at(3 * group + 2)}},
                                   std::vector<user_data::condition_group>());
        }
        return {user_data::condition_group("", std::nullopt, true, {}, std::move(subgroups)), true, true, 0, "", data_structures::exclusions(), 1000, 1};
    }

    void live_results_hear_many_branches(const std::filesystem::path& file) {
        const user_data::loaded_game game = user_data::loaded_game::load(file);
        stopping_results below;
        (void) user_data::run_search(one_of_three_groups(game.get_data(), 6), game, below);
        CHECK(below.branch_count_told() == 0);
        stopping_results above;
        (void) user_data::run_search(one_of_three_groups(game.get_data(), 7), game, above);
        CHECK(above.branch_count_told() == 2187);
    }

    // the player's case: Attack Up (Medium) and one of three sharpness skills, three branches
    user_data::search_conditions sharpening_conditions(const data_structures::exclusions& excluded = {}) {
        const user_data::condition_group tree("", std::nullopt, true, {{"Attack Up (Medium)"}},
                                              {{"Sharpening", 1, true, {{"Sharpness +1"}, {"Sharp Sword"}, {"Sharpening Skl Inc"}}, {}}});
        return {tree, true, true, 0, "", excluded, 1000, 100};
    }

    // every search sends one message, so the messages count the searches
    class counting_progress : public user_data::extra_progress {
    private:
        std::atomic<std::size_t> searches = 0;

    public:
        void message(const std::string& line) override {
            extra_progress::message(line);
            searches.fetch_add(1);
        }

        [[nodiscard]] std::size_t search_count() const {
            return searches.load();
        }
    };

    // with the two highest rarities the best sets stay and the search takes a seventh of the time, and more rows miss a branch
    const data_structures::exclusions& high_rarity() {
        static const data_structures::exclusions EXCLUDED({}, {}, {}, 9, 10);
        return EXCLUDED;
    }

    // the longest search of these tests, so they share one
    struct extra_search {
        // before the result, which its search tells about
        counting_progress progress;
        user_data::extra_result result;

        explicit extra_search(const std::filesystem::path& file) : result(user_data::find_extra_thresholds(sharpening_conditions(high_rarity()), user_data::loaded_game::load(file), progress)) {
        }
    };

    const extra_search& sharpening_extra(const std::filesystem::path& file) {
        static const extra_search SEARCH(file);
        return SEARCH;
    }

    void extra_on_a_tree_reports_branches(const std::filesystem::path& file) {
        const user_data::loaded_game game = user_data::loaded_game::load(file);
        const user_data::search_conditions conditions = sharpening_conditions();
        const auto& [progress, result] = sharpening_extra(file);
        CHECK(result.is_complete() && result.has_base_sets());
        CHECK(result.get_branch_names() == user_data::branch_names(conditions.get_condition(), game.get_data()));
        CHECK(result.get_branch_names().size() == 3);
        CHECK(progress.branch_names() == result.get_branch_names());
        CHECK(!result.get_found().empty());
        for (const user_data::extra_combination& row : result.get_found()) {
            CHECK(row.get_branch_defences().size() == 3);
            int best = -1;
            for (const std::optional<int>& defence : row.get_branch_defences()) {
                best = std::max(best, defence.value_or(-1));
            }
            CHECK(best == row.get_best_defence());
        }
        const std::vector<std::vector<std::string>> branches = user_data::branch_thresholds(conditions.get_condition(), game.get_data());
        for (const std::string extra : {"Guts", "Earplug"}) {
            const auto found = std::ranges::find_if(result.get_found(), [&](const user_data::extra_combination& row) { return row.get_skills().front() == extra; });
            if (found == result.get_found().end()) {
                continue;
            }
            for (std::size_t branch = 0; branch < branches.size(); branch++) {
                std::vector<std::string> wanted = branches.at(branch);
                wanted.push_back(extra);
                user_data::live_results live(1);
                const user_data::search_conditions alone(wanted, true, true, 0, "", high_rarity(), 1000, 1);
                const search_logic::search_result sets = user_data::run_search(alone, game, live);
                const std::optional<int> expected = sets.get_sets().empty() ? std::nullopt : std::optional<int>(sets.get_sets().front().get_final_defence());
                CHECK(found->get_branch_defences().at(branch) == expected);
            }
        }
    }

    // a threshold of a group is asked for already, so it is no extra skill, reachable or not
    void extra_offers_no_threshold_of_a_group(const std::filesystem::path& file) {
        const user_data::extra_result& result = sharpening_extra(file).result;
        const auto offered = [&](const std::vector<std::string>& combination) {
            return std::ranges::contains(result.get_unreachable(), combination) ||
                   std::ranges::any_of(result.get_found(), [&](const user_data::extra_combination& row) { return row.get_skills() == combination; });
        };
        for (const std::string asked : {"Sharpness +1", "Sharp Sword", "Sharpening Skl Inc", "Attack Up (Medium)", "Attack Up (Small)"}) {
            CHECK(!offered({asked}));
        }
        CHECK(offered({"Attack Up (Large)"}));
    }

    // Dragon Res +10 beside Stealth adds more than Dragon Res +5 does, and a level the search has already does not count
    void extra_levels_start_above_the_search(const std::filesystem::path& file) {
        const user_data::loaded_game game = user_data::loaded_game::load(file);
        const auto levels = [&game](const std::vector<std::string>& chosen) {
            return user_data::book_for({chosen, false, true, 0, "", data_structures::exclusions(), 1000, 100}, game).levels();
        };
        const std::map<std::string, int> free = levels({"Guts"});
        CHECK(free.at("Dragon Res +5") == 1);
        CHECK(free.at("Dragon Res +10") == 2);
        CHECK(free.at("Stealth") == 1);
        CHECK(free.at("Attack Up (Large)") == 3);
        const std::map<std::string, int> above = levels({"Dragon Res +5"});
        CHECK(!above.contains("Dragon Res +5"));
        CHECK(above.at("Dragon Res +10") == 1);
    }

    // the player's case: Reckless Abandon+3 in a group, a set cannot have +1 beside it
    void extra_leaves_out_lower_ones_of_a_group(const std::filesystem::path& file) {
        const user_data::loaded_game game = user_data::loaded_game::load(file);
        const auto candidates = [&game](const bool enabled) {
            const user_data::condition_group inner("", std::nullopt, true, {{"Reckless Abandon+3", enabled}}, {});
            const user_data::condition_group tree("", std::nullopt, true, {{"Guts"}}, {{"", 1, true, {{"Attack Up (Medium)"}}, {inner}}});
            return user_data::extra_candidates({tree, true, true, 0, "", data_structures::exclusions(), 1000, 100}, game);
        };
        const std::vector<std::string> offered = candidates(true);
        for (const std::string asked : {"Reckless Abandon+1", "Reckless Abandon+2", "Reckless Abandon+3", "Attack Up (Small)", "Attack Up (Medium)", "Guts"}) {
            CHECK(!std::ranges::contains(offered, asked));
        }
        // more than the group asks for is worth adding
        CHECK(std::ranges::contains(offered, std::string("Attack Up (Large)")));
        // what is switched off counts for nothing
        CHECK(std::ranges::contains(candidates(false), std::string("Reckless Abandon+1")));
    }

    // on a tree of three branches a candidate costs the three branches and no search of the whole tree
    void extra_on_a_tree_searches_only_branches(const std::filesystem::path& file) {
        const auto& [progress, result] = sharpening_extra(file);
        CHECK(result.is_complete());
        CHECK(progress.search_count() == 1 + 3 * progress.progress().second);
    }

    void extra_without_groups_has_no_branches(const std::filesystem::path& file) {
        const user_data::loaded_game game = user_data::loaded_game::load(file);
        user_data::extra_progress progress;
        const user_data::extra_result result = user_data::find_extra_thresholds(one_threshold(), game, progress);
        CHECK(result.get_branch_names().empty());
        CHECK(progress.branch_names().empty());
        CHECK(std::ranges::all_of(result.get_found(), [](const user_data::extra_combination& row) { return row.get_branch_defences().empty(); }));
    }

    // the files setsmith-search --extra-skills wrote on 2026-11-10 for the reference search
    void test_extra_matches_the_command_line_for_the_reference(const std::filesystem::path& file) {
        const user_data::loaded_game game = user_data::loaded_game::load(file);
        const user_data::search_conditions conditions(reference_thresholds, false, true, 3, "", data_structures::exclusions(), 1000, 100);
        user_data::extra_progress progress;
        const user_data::extra_result result = user_data::find_extra_thresholds(conditions, game, progress);
        CHECK(extra_names(result) == std::vector<std::string>({"TerrainDamageHalf", "TerrainDamageNegate"}));
        CHECK(result.has_base_sets());
        CHECK(result.is_complete());
        CHECK((progress.progress() == std::pair<std::size_t, std::size_t>(144, 144)));
    }

    void test_extra_for_one_threshold(const std::filesystem::path& file) {
        const user_data::loaded_game game = user_data::loaded_game::load(file);
        user_data::extra_progress progress;
        const user_data::extra_result result = user_data::find_extra_thresholds(one_threshold(), game, progress);
        const std::vector<std::string> names = extra_names(result);
        CHECK(names.size() == 136);
        CHECK((progress.progress() == std::pair<std::size_t, std::size_t>(145, 145)));
        for (const std::string unreachable : {"Emboldened", "Fiery Protection", "Frosty Protection", "Metallic Protection", "Recoil Reduction +2", "Reloading Speed +3",
                                              "Self-Defense", "Stellar Hunter", "Straight & True"}) {
            CHECK(std::ranges::find(names, unreachable) == names.end());
        }
        CHECK(std::ranges::find(names, std::string("Comrade Attack Up")) != names.end());
        // lower thresholds of the chosen skill are no candidates
        CHECK(std::ranges::find(names, std::string("Attack Up (Small)")) == names.end());
        CHECK(std::ranges::find(names, std::string("Attack Up (Medium)")) == names.end());
        for (const std::string threshold : {"Earplug", "Evade +2"}) {
            const auto found = std::ranges::find_if(result.get_found(), [&](const user_data::extra_combination& extra) { return extra.get_skills().front() == threshold; });
            CHECK(found != result.get_found().end());
            user_data::live_results live(100);
            const search_logic::search_result sets = user_data::run_search(with_threshold(one_threshold(), threshold), game, live);
            CHECK(!sets.get_sets().empty());
            if (found != result.get_found().end() && !sets.get_sets().empty()) {
                CHECK(found->get_best_defence() == sets.get_sets().front().get_final_defence());
            }
        }
    }

    void test_extra_without_base_sets(const std::filesystem::path& file) {
        const user_data::loaded_game game = user_data::loaded_game::load(file);
        user_data::live_results live(100);
        CHECK(user_data::run_search(nothing_to_search(), game, live).get_sets().empty());
        user_data::extra_progress progress;
        const user_data::extra_result result = user_data::find_extra_thresholds(nothing_to_search(), game, progress);
        CHECK(!result.has_base_sets());
        CHECK(result.get_found().empty());
        CHECK(result.is_complete());
        CHECK((progress.progress() == std::pair<std::size_t, std::size_t>(0, 0)));
    }

    // asks to stop while the fourth candidate is searched
    class stop_after_three : public user_data::extra_progress {
    public:
        std::size_t reachable = 0;

        void candidate_done(std::vector<std::string> combination, std::optional<user_data::extra_combination> found) override {
            reachable += found.has_value() ? 1 : 0;
            extra_progress::candidate_done(std::move(combination), std::move(found));
        }

        void unit_done(std::size_t, std::size_t) override {
            if (progress().first == 3) {
                request_stop();
            }
        }
    };

    // stops after so many units of the search without extra thresholds, before the candidates are known
    class stop_in_first_search : public user_data::extra_progress {
    private:
        std::size_t last;

    public:
        explicit stop_in_first_search(const std::size_t last) : last(last) {
        }

        void unit_done(const std::size_t done_units, std::size_t) override {
            if (progress().second == 0 && done_units >= last) {
                request_stop();
            }
        }
    };

    std::optional<int> best_defence_of(const user_data::search_conditions& conditions, const user_data::loaded_game& game) {
        user_data::live_results live(1);
        const search_logic::search_result sets = user_data::run_search(conditions, game, live);
        return sets.get_sets().empty() ? std::nullopt : std::optional<int>(sets.get_sets().front().get_final_defence());
    }

    std::optional<int> defence_of(const std::optional<data_structures::armor_set>& set) {
        return set.has_value() ? std::optional<int>(set->get_final_defence()) : std::nullopt;
    }

    void extra_tells_the_defence_without_extras(const std::filesystem::path& file) {
        const user_data::loaded_game game = user_data::loaded_game::load(file);
        const user_data::search_conditions conditions = one_threshold();
        const std::optional<int> expected = best_defence_of(conditions, game);
        CHECK(expected.has_value());
        user_data::extra_progress progress;
        const user_data::extra_result result = user_data::find_extra_thresholds(conditions, game, progress);
        CHECK(result.get_base_defence() == expected);
        CHECK(progress.base_defence() == expected);
        // a run stopped later still knows it
        stop_after_three stopping;
        const user_data::extra_result stopped = user_data::find_extra_thresholds(conditions, game, stopping);
        CHECK(!stopped.is_complete() && stopped.get_base_defence() == expected);
        user_data::extra_progress never;
        never.request_stop();
        CHECK(!user_data::find_extra_thresholds(conditions, game, never).get_base_defence().has_value());
        CHECK(!never.base_defence().has_value());
        user_data::extra_progress nothing;
        CHECK(!user_data::find_extra_thresholds(nothing_to_search(), game, nothing).get_base_defence().has_value());
        // stopped during the first search, which had a set already: a better one may have come
        bool had_a_set = false;
        for (std::size_t units = 1; units <= 64 && !had_a_set; units *= 2) {
            stop_in_first_search early(units);
            const user_data::extra_result cut = user_data::find_extra_thresholds(conditions, game, early);
            if (early.should_stop() && cut.has_base_sets()) {
                had_a_set = true;
                CHECK(!cut.get_base_defence().has_value());
                CHECK(!early.base_defence().has_value());
            }
        }
        CHECK(had_a_set);
    }

    // Attack Up (Large) takes the place of Attack Up (Medium) of the condition
    void extra_sets_match_the_rows(const std::filesystem::path& file) {
        const user_data::loaded_game game = user_data::loaded_game::load(file);
        const user_data::search_conditions conditions = sharpening_conditions();
        user_data::extra_progress progress;
        const user_data::extra_result rows =
            user_data::find_combinations(conditions, game, {{"Guts"}, {"Attack Up (Large)"}, {"Attack Up (Large)", "Guts"}, {"Carving Celebrity"}}, progress);
        CHECK(rows.get_found().size() >= 3);
        std::size_t missing = 0;
        for (const user_data::extra_combination& row : rows.get_found()) {
            for (std::size_t branch = 0; branch < row.get_branch_defences().size(); branch++) {
                const user_data::extra_sets sets = user_data::find_extra_sets(conditions, game, row.get_skills(), branch, progress);
                CHECK(defence_of(sets.get_best()) == row.get_branch_defences().at(branch));
                missing += sets.get_best().has_value() ? 0 : 1;
                CHECK(std::ranges::all_of(row.get_skills(), [&](const std::string& skill) { return std::ranges::contains(sets.get_wanted(), skill); }));
                CHECK(std::ranges::contains(sets.get_wanted(), std::string("Attack Up (Medium)")) !=
                      std::ranges::contains(row.get_skills(), std::string("Attack Up (Large)")));
            }
        }
        CHECK(missing > 0);
        user_data::extra_progress single_progress;
        const user_data::extra_result single = user_data::find_combinations(one_threshold(), game, {{"Guts"}}, single_progress);
        CHECK(single.get_found().size() == 1);
        CHECK(defence_of(user_data::find_extra_sets(one_threshold(), game, {"Guts"}, 0, single_progress).get_best()) ==
              std::optional(single.get_found().front().get_best_defence()));
    }

    void extra_sets_offer_one_without_penalties(const std::filesystem::path& file) {
        const user_data::loaded_game game = user_data::loaded_game::load(file);
        const auto limited = [](const user_data::search_conditions& conditions, const int penalties) {
            return user_data::search_conditions(conditions.get_condition(), conditions.is_blademaster(), conditions.is_male(), conditions.get_weapon_decoration_slots(), "",
                                                conditions.get_excluded(), penalties, 1);
        };
        std::size_t with = 0;
        std::size_t only_with = 0;
        std::size_t clean = 0;
        for (const std::string& extra : user_data::extra_candidates(one_threshold(), game)) {
            user_data::extra_progress progress;
            const user_data::extra_sets sets = user_data::find_extra_sets(one_threshold(), game, {extra}, 0, progress);
            if (!sets.get_best().has_value()) {
                continue;
            }
            const bool negative = std::ranges::any_of(sets.get_best()->get_reached_thresholds(), [](const auto& threshold) { return threshold.get_value() < 0; });
            CHECK(sets.has_penalties() == negative);
            if (!negative) {
                clean++;
                CHECK(!sets.get_without_penalties().has_value());
                continue;
            }
            with++;
            only_with += sets.get_without_penalties().has_value() ? 0 : 1;
            CHECK(defence_of(sets.get_without_penalties()) == best_defence_of(limited(with_threshold(one_threshold(), extra), 0), game));
            // the search already allows no penalties
            CHECK(!user_data::find_extra_sets(limited(one_threshold(), 0), game, {extra}, 0, progress).has_penalties());
        }
        std::cout << "extra_sets_offer_one_without_penalties: " << clean << " clean, " << with << " with penalties, " << only_with << " only with\n";
        CHECK(clean > 0 && with > 0);
    }

    // Distraction is asked for, so it is no penalty; every other negative threshold is
    void extra_sets_count_no_wanted_negative(const std::filesystem::path& file) {
        const user_data::loaded_game game = user_data::loaded_game::load(file);
        const user_data::search_conditions conditions({"Attack Up (Large)", "Distraction"}, true, true, 0, "", data_structures::exclusions(), 1000, 1);
        std::size_t only_wanted = 0;
        for (const std::string extra : {"Guts", "Earplug", "Adrenaline +1", "Bomber", "Alchemy", "Focus"}) {
            user_data::extra_progress progress;
            const user_data::extra_sets sets = user_data::find_extra_sets(conditions, game, {extra}, 0, progress);
            if (!sets.get_best().has_value()) {
                continue;
            }
            const bool unwanted = std::ranges::any_of(sets.get_best()->get_reached_thresholds(), [](const auto& threshold) {
                return threshold.get_value() < 0 && threshold.get_name() != "Distraction";
            });
            CHECK(sets.has_penalties() == unwanted);
            only_wanted += unwanted ? 0 : 1;
        }
        CHECK(only_wanted > 0);
    }

    void extra_sets_stopped_are_empty(const std::filesystem::path& file) {
        const user_data::loaded_game game = user_data::loaded_game::load(file);
        user_data::extra_progress stopped;
        stopped.request_stop();
        const user_data::extra_sets sets = user_data::find_extra_sets(one_threshold(), game, {"Guts"}, 0, stopped);
        CHECK(!sets.get_best().has_value() && !sets.has_penalties() && !sets.get_without_penalties().has_value());
    }

    void stop_during_a_candidate_is_not_counted(const std::filesystem::path& file) {
        const user_data::loaded_game game = user_data::loaded_game::load(file);
        stop_after_three progress;
        const user_data::extra_result result = user_data::find_extra_thresholds(one_threshold(), game, progress);
        CHECK(!result.is_complete());
        CHECK(progress.progress().first == 3);
        CHECK(result.get_found().size() == progress.reachable);
        CHECK(extra_names(result).size() == progress.snapshot().size());
        user_data::extra_progress stopped;
        stopped.request_stop();
        const user_data::extra_result none = user_data::find_extra_thresholds(one_threshold(), game, stopped);
        CHECK(!none.is_complete());
        CHECK(none.get_found().empty());
    }

    // Attack Up (Large) with few pieces: every pair of reachable extra skills is searched once and agrees with the search of the set
    void combinations_match_every_pair(const std::filesystem::path& file) {
        const auto started = std::chrono::steady_clock::now();
        const user_data::loaded_game game = user_data::loaded_game::load(file);
        const user_data::search_conditions conditions({"Attack Up (Large)"}, true, true, 0, "", data_structures::exclusions({}, {}, {}, 1, 3), 0, 100);
        user_data::extra_progress first_progress;
        const user_data::extra_result first = user_data::find_extra_thresholds(conditions, game, first_progress);
        CHECK(first.is_complete() && first.has_base_sets());
        user_data::combination_book book = user_data::book_for(conditions, game);
        for (const user_data::extra_combination& found : first.get_found()) {
            book.record(found.get_skills(), true);
        }
        for (const std::vector<std::string>& unreachable : first.get_unreachable()) {
            book.record(unreachable, false);
        }
        CHECK(first.get_found().size() + first.get_unreachable().size() == game.get_data().extra_candidates(conditions.wanted_thresholds()).size());
        book.finish_first_round();
        user_data::extra_progress second_progress;
        const user_data::extra_result second = user_data::find_combinations(conditions, game, book.next_round_for_all(), second_progress);
        CHECK(second.is_complete());
        std::map<std::vector<std::string>, const user_data::extra_combination*> found_pairs;
        for (const user_data::extra_combination& found : second.get_found()) {
            found_pairs.emplace(found.get_skills(), &found);
        }
        std::set<std::vector<std::string>> unreachable_pairs(second.get_unreachable().begin(), second.get_unreachable().end());
        const std::vector<data_structures::skill_threshold> singles = game.get_data().thresholds_of_names(extra_names(first));
        const user_data::search_conditions one_set(conditions.wanted_thresholds(), true, true, 0, "", conditions.get_excluded(), 0, 1);
        std::size_t pairs = 0;
        for (std::size_t i = 0; i < singles.size(); i++) {
            for (std::size_t j = i + 1; j < singles.size(); j++) {
                if (singles.at(i).get_skill_id() == singles.at(j).get_skill_id()) {
                    continue;
                }
                pairs++;
                const std::vector<std::string> pair = user_data::canonical({singles.at(i).get_name(), singles.at(j).get_name()});
                user_data::search_conditions wanted = with_threshold(with_threshold(one_set, pair.at(0)), pair.at(1));
                user_data::live_results live(1);
                const search_logic::search_result sets = user_data::run_search(wanted, game, live);
                const auto found = found_pairs.find(pair);
                CHECK((found != found_pairs.end()) == !sets.get_sets().empty());
                CHECK((found == found_pairs.end()) == unreachable_pairs.contains(pair));
                if (found != found_pairs.end() && !sets.get_sets().empty()) {
                    CHECK(found->second->get_best_defence() == sets.get_sets().front().get_final_defence());
                }
            }
        }
        CHECK(found_pairs.size() + unreachable_pairs.size() == pairs);
        CHECK(second.get_found().size() + second.get_unreachable().size() == pairs);
        CHECK(pairs > 0 && !found_pairs.empty() && !unreachable_pairs.empty());
        const auto seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
        std::cout << "combinations_match_every_pair: " << singles.size() << " singles, " << pairs << " pairs, " << found_pairs.size() << " reachable, " << seconds
                  << " s\n";
    }

    // Cat Attack Jewel is the only source of Comrade Attack
    void exclusions_apply_to_the_candidates(const std::filesystem::path& file) {
        const user_data::loaded_game game = user_data::loaded_game::load(file);
        const user_data::search_conditions without_jewel = one_threshold(data_structures::exclusions({}, {"Cat Attack Jewel"}, {}, 1, 10));
        user_data::live_results live(100);
        CHECK(user_data::run_search(with_threshold(without_jewel, "Comrade Attack Up"), game, live).get_sets().empty());
        user_data::extra_progress progress;
        const std::vector<std::string> names = extra_names(user_data::find_extra_thresholds(without_jewel, game, progress));
        CHECK(std::ranges::find(names, std::string("Comrade Attack Up")) == names.end());
        CHECK(names.size() == 135);
    }
}

namespace {
    std::string from_hex(const std::string& hex) {
        std::string out;
        for (size_t i = 0; i < hex.size(); i += 2) {
            out.push_back(static_cast<char>(std::stoi(hex.substr(i, 2), nullptr, 16)));
        }
        return out;
    }

    std::string to_hex(const std::string& bytes) {
        static constexpr char digits[] = "0123456789abcdef";
        std::string out;
        for (const unsigned char c : bytes) {
            out.push_back(digits[c >> 4]);
            out.push_back(digits[c & 15]);
        }
        return out;
    }

    void aes128_fips197() {
        const save_game::aes128 c1(from_hex("000102030405060708090a0b0c0d0e0f"));
        CHECK(to_hex(c1.decrypt_block(from_hex("69c4e0d86a7b0430d8cdb78070b4c55a"))) == "00112233445566778899aabbccddeeff");
        const save_game::aes128 b(from_hex("2b7e151628aed2a6abf7158809cf4f3c"));
        CHECK(to_hex(b.decrypt_block(from_hex("3925841d02dc09fbdc118597196a0b32"))) == "3243f6a8885a308d313198a2e0370734");
    }

    void aes128_cbc_chains() {
        const std::string block = from_hex("69c4e0d86a7b0430d8cdb78070b4c55a");
        const std::string plain = save_game::aes128_cbc_decrypt(from_hex("000102030405060708090a0b0c0d0e0f"), block + block);
        std::string second = from_hex("00112233445566778899aabbccddeeff");
        for (size_t i = 0; i < 16; i++) {
            second[i] = static_cast<char>(second[i] ^ block[i]);
        }
        CHECK(plain.size() == 32);
        CHECK(to_hex(plain.substr(0, 16)) == "00112233445566778899aabbccddeeff");
        CHECK(plain.substr(16) == second);
    }

    void aes128_rejects_bad_lengths() {
        CHECK(throws([] { (void) save_game::aes128(std::string(15, 'k')); }));
        CHECK(throws([] { (void) save_game::aes128_cbc_decrypt(std::string(16, 'k'), std::string(17, 'd')); }));
        CHECK(throws([] { (void) save_game::aes128(std::string(16, 'k')).decrypt_block(std::string(15, 'd')); }));
    }

    void sha1_fips180() {
        CHECK(to_hex(save_game::sha1("")) == "da39a3ee5e6b4b0d3255bfef95601890afd80709");
        CHECK(to_hex(save_game::sha1("abc")) == "a9993e364706816aba3e25717850c26c9cd0d89d");
        CHECK(to_hex(save_game::sha1("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq")) == "84983e441c3bd26ebaae4aa1f95129e5e54670f1");
        CHECK(to_hex(save_game::sha1(std::string(1000000, 'a'))) == "34aa973cd4c4daa4f61eeb2bdbad27316534016f");
    }

    std::optional<save_game::save_error::reason> reason_of(const std::function<void()>& action) {
        try {
            action();
        }
        catch (const save_game::save_error& error) {
            return error.get_reason();
        }
        return std::nullopt;
    }

    void write_bytes(const std::filesystem::path& file, const std::string& bytes) {
        std::ofstream out(file, std::ios::binary);
        out << bytes;
    }

    void unlock_reports_reasons(const std::filesystem::path& database) {
        const user_data::loaded_game game = user_data::loaded_game::load(database);
        const std::string bytes = save_game_test::made_up_save(save_game_test::sample_hunters(game), game.get_save_cipher());
        const std::filesystem::path directory = fresh_directory("unlock reasons");
        std::string changed = bytes;
        changed.at(changed.size() / 2) = static_cast<char>(changed.at(changed.size() / 2) ^ 1);
        write_bytes(directory / "changed.BIN", changed);
        write_bytes(directory / "short.BIN", bytes.substr(0, bytes.size() - 1));
        write_bytes(directory / "tiny.BIN", bytes.substr(0, 100));
        const auto unlock_file = [&](const std::string& name) {
            return reason_of([&] { (void) save_game::unlock(save_game::read_file(directory / name), game.get_save_cipher()); });
        };
        CHECK(unlock_file("changed.BIN") == save_game::save_error::reason::damaged);
        CHECK(unlock_file("short.BIN") == save_game::save_error::reason::not_a_save);
        CHECK(unlock_file("tiny.BIN") == save_game::save_error::reason::not_a_save);
        CHECK(reason_of([&] { (void) save_game::read_file(directory / "none.BIN"); }) == save_game::save_error::reason::unreadable);
        CHECK(reason_of([&] { (void) save_game::read_file(directory); }) == save_game::save_error::reason::unreadable);
        const save_game::save_error damaged(save_game::save_error::reason::damaged);
        CHECK(std::string(damaged.what()) == "Damaged save or another game.");
        CHECK(std::string(save_game::save_error(save_game::save_error::reason::unreadable).what()) == "Cannot read the file.");
        CHECK(std::string(save_game::save_error(save_game::save_error::reason::not_a_save).what()) == "Not a save file.");
        CHECK(std::string(save_game::save_error(save_game::save_error::reason::unknown_equipment).what()) == "The save holds equipment the game data does not know.");
    }

    // a file far larger than a save, the ISO for one, is refused before it is read
    void read_file_refuses_a_huge_file() {
        const std::filesystem::path file = fresh_directory("huge save") / "huge.BIN";
        write_bytes(file, std::string(4 * 1024 * 1024 + 16, '\0'));
        CHECK(reason_of([&] { (void) save_game::read_file(file); }) == save_game::save_error::reason::not_a_save);
    }

    // a save locked with made up Japanese keys the other way round than the game unlocks it
    void unlock_tries_japan_second() {
        std::string table;
        for (int i = 0; i < 256; i++) {
            table += static_cast<char>((i * 5 + 1) & 0xFF);
        }
        const user_data::save_cipher_data cipher(table, 0x215F, 0xDFA3, 0x215F, 0xFF8F, 0xDFA3, 0xFFEF, std::string(16, 'J'), "japanese salt 012345", std::string(16, 'W'),
                                                 "western salt 0123456");
        // 16 header bytes and 0x142280 bytes of data, SHA1 and seed, just above the shortest save
        std::string data;
        for (std::size_t i = 0; i < 0x142280 - 20 - 4; i++) {
            data += static_cast<char>((i * 31 + i / 7) & 0xFF);
        }
        const std::string file = save_game_test::lock_save(data, cipher, true, 0x12345678);
        // game data with broken constants gives a damaged save, not a division by 0 or an out of range text
        const user_data::save_cipher_data no_modulus(table, 0x215F, 0xDFA3, 0x215F, 0, 0xDFA3, 0xFFEF, cipher.get_japan_key(), cipher.get_japan_salt(),
                                                     std::string(16, 'W'), "western salt 0123456");
        CHECK(reason_of([&] { (void) save_game::unlock(file, no_modulus); }) == save_game::save_error::reason::damaged);
        const user_data::save_cipher_data short_table(table.substr(0, 100), 0x215F, 0xDFA3, 0x215F, 0xFF8F, 0xDFA3, 0xFFEF, cipher.get_japan_key(),
                                                      cipher.get_japan_salt(), std::string(16, 'W'), "western salt 0123456");
        CHECK(reason_of([&] { (void) save_game::unlock(file, short_table); }) == save_game::save_error::reason::damaged);
        const std::optional<save_game::save_error::reason> refused = reason_of([&] { (void) save_game::unlock(file, cipher); });
        CHECK(refused == std::nullopt);
        if (refused) {
            return;
        }
        const save_game::unlocked_save unlocked = save_game::unlock(file, cipher);
        CHECK(unlocked.get_region() == save_game::region::japan);
        CHECK(unlocked.get_data() == data);
        const user_data::save_cipher_data other(table, 0x215F, 0xDFA3, 0x215F, 0xFF8F, 0xDFA3, 0xFFEF, std::string(16, 'K'), "japanese salt 012345", std::string(16, 'W'),
                                                "western salt 0123456");
        CHECK(reason_of([&] { (void) save_game::unlock(file, other); }) == save_game::save_error::reason::damaged);
    }

    // the unlocked data of a save with three empty hunter blocks, to write single fields into
    class fake_unlocked {
    public:
        static constexpr std::array<std::size_t, 3> BLOCKS = {0xB60, 0x6BC60, 0xD6D60};
        std::string data = std::string(0xD6D60 + 0x6B100, '\0');

        void u8(const int hunter, const std::size_t at, const unsigned value) {
            data.at(BLOCKS.at(static_cast<std::size_t>(hunter)) + at) = static_cast<char>(value & 0xFF);
        }

        void u16(const int hunter, const std::size_t at, const unsigned value) {
            u8(hunter, at, value);
            u8(hunter, at + 1, value >> 8);
        }

        void u32(const int hunter, const std::size_t at, const unsigned value) {
            u16(hunter, at, value);
            u16(hunter, at + 2, value >> 16);
        }

        // the bit of an item obtained, two of them add a page of 100 to the boxes
        void obtained(const int hunter, const unsigned item) {
            const std::size_t at = 0x6AC54 + (item >> 5) * 4 + ((item & 31) >> 3);
            u8(hunter, at, static_cast<unsigned char>(data.at(BLOCKS.at(static_cast<std::size_t>(hunter)) + at)) | (1u << (item & 7)));
        }

        void box_item(const int hunter, const std::size_t entry, const unsigned item, const unsigned count) {
            u16(hunter, 0x3428 + 4 * entry, item);
            u16(hunter, 0x3428 + 4 * entry + 2, count);
        }

        void equipment(const int hunter, const std::size_t entry, const unsigned kind, const unsigned id, const unsigned field, const std::array<unsigned, 3>& decorations = {}) {
            const std::size_t at = 0x548 + 12 * entry;
            u8(hunter, at, 1);
            u8(hunter, at + 1, kind);
            u16(hunter, at + 2, id);
            u16(hunter, at + 4, field);
            for (std::size_t i = 0; i < 3; i++) {
                u16(hunter, at + 6 + 2 * i, decorations.at(i));
            }
        }

        [[nodiscard]] save_game::unlocked_save save() const {
            return {save_game::region::western, data};
        }
    };

    void hunter_block_reads_entries() {
        fake_unlocked save;
        // the name "A" and e acute, one of the two page items, so the boxes hold 900 entries
        save.u16(0, 0x4A0, 'A');
        save.u16(0, 0x4A2, 0x00E9);
        save.obtained(0, 0x33D);
        save.box_item(0, 850, 12, 3);
        save.box_item(1, 850, 12, 3);
        save.u16(0, 0x43C8 + 4 * 23, 7);
        save.u16(0, 0x43C8 + 4 * 23 + 2, 2);
        save.equipment(0, 850, 6, 293, 0x21, {0, 960, 0});
        // the most money the game holds
        save.u32(0, 0x696F0, 9999999);
        // any sex byte but 0 is a female hunter
        save.u8(1, 0x4B3, 2);
        const std::vector<save_game::hunter_block> hunters = save_game::hunters_of(save.save());
        CHECK(hunters.size() == 3);
        if (hunters.size() != 3) {
            return;
        }
        CHECK(hunters.at(0).get_slot() == 0 && hunters.at(2).get_slot() == 2);
        CHECK(hunters.at(0).get_name() == "A\xC3\xA9");
        CHECK(hunters.at(1).get_name().empty());
        CHECK(hunters.at(0).get_item_box() == (std::vector<std::pair<int, int>>{{12, 3}}));
        CHECK(hunters.at(0).get_pouch() == (std::vector<std::pair<int, int>>{{7, 2}}));
        CHECK(hunters.at(0).get_money() == 9999999 && hunters.at(1).get_money() == 0);
        CHECK(hunters.at(0).get_sex() == search_logic::hunter_sex::male && hunters.at(1).get_sex() == search_logic::hunter_sex::female);
        CHECK(hunters.at(2).get_sex() == search_logic::hunter_sex::male);
        CHECK(hunters.at(0).get_equipment().size() == 1);
        if (!hunters.at(0).get_equipment().empty()) {
            const save_game::box_entry& entry = hunters.at(0).get_equipment().at(0);
            CHECK(entry.get_kind() == 6 && entry.get_id() == 293 && entry.get_field4() == 0x21);
            CHECK(entry.get_decorations() == std::vector<int>{960});
        }
        // without the page item the box has 800 entries and entry 850 is outside
        CHECK(hunters.at(1).get_item_box().empty());
        fake_unlocked cut;
        cut.data.resize(cut.data.size() - 1);
        CHECK(reason_of([&] { (void) save_game::hunters_of(cut.save()); }) == save_game::save_error::reason::not_a_save);
    }

    void progress_comes_from_the_save(const std::filesystem::path& database) {
        const user_data::loaded_game game = user_data::loaded_game::load(database);
        std::set<int> materials;
        for (const user_data::material_entry& material : game.get_materials()) {
            materials.insert(material.get_item_id());
        }
        const int first = *materials.begin();
        const int last = *materials.rbegin();
        int no_material = 1;
        while (materials.contains(no_material)) {
            no_material++;
        }
        CHECK(first != last && game.item_name(no_material).has_value());
        fake_unlocked save;
        for (const int item : {first, last, no_material}) {
            save.obtained(1, static_cast<unsigned>(item));
        }
        save.u16(1, 0x4B8, 4);
        // the last quest has the highest bit of the last byte
        save.u8(0, 0x4428, 1);
        save.u8(0, 0x4428 + 35, 0x80);
        save.u8(0, 0x4428 + 62, 0x80);
        const std::vector<save_game::hunter_block> hunters = save_game::hunters_of(save.save());
        CHECK(hunters.at(1).has_obtained(first) && hunters.at(1).has_obtained(no_material) && !hunters.at(0).has_obtained(first));
        CHECK(hunters.at(1).get_level() == 4 && hunters.at(0).get_level() == 0);
        std::vector<std::string> names = {*game.item_name(first), *game.item_name(last)};
        std::ranges::sort(names);
        CHECK(save_game::owned_from(hunters.at(1), game).get_progress() == user_data::hunter_progress(names, 4));
        CHECK(save_game::owned_from(hunters.at(0), game).get_progress() == user_data::hunter_progress({}, 0, {0, 287, 503}));
        CHECK(hunters.at(0).get_cleared() == std::set<int>({0, 287, 503}) && hunters.at(1).get_cleared().empty());
        CHECK(save_game::owned_from(hunters.at(0), game).get_progress()->get_cleared() == hunters.at(0).get_cleared());
        // no level is above the last quest, the other hunters of such a save can still be read
        save.u16(1, 0x4B8, 15);
        const std::vector<save_game::hunter_block> broken = save_game::hunters_of(save.save());
        CHECK(reason_of([&] { (void) save_game::owned_from(broken.at(1), game); }) == save_game::save_error::reason::damaged);
        CHECK(save_game::owned_from(broken.at(0), game).get_progress().has_value());
    }

    void recipe_shows_by_the_rule_of_the_game() {
        using enum user_data::smithy_rule;
        const std::vector<data_structures::material_amount> materials = {{1, "Hard Ticket", 1}, {2, "Dragonite Ore", 2}, {3, "Iron Ore", 3}};
        const user_data::smithy_recipe by_keys(materials, {1, 2}, keys, data_structures::step_kind::ticket);
        CHECK(!user_data::is_shown(by_keys, {}, {}, 0));
        CHECK(!user_data::is_shown(by_keys, {1}, {}, 14));
        CHECK(!user_data::is_shown(by_keys, {1, 3}, {}, 14));
        CHECK(user_data::is_shown(by_keys, {1, 2}, {}, 0));
        // enough of everything shows it without the keys, one short does not
        CHECK(user_data::is_shown(by_keys, {}, {{1, 1}, {2, 2}, {3, 3}}, 0));
        CHECK(!user_data::is_shown(by_keys, {}, {{1, 1}, {2, 2}, {3, 2}}, 0));
        CHECK(!user_data::is_shown(by_keys, {}, {{1, 1}, {2, 2}}, 0));
        CHECK(user_data::is_shown(user_data::smithy_recipe(materials, {}, always, data_structures::step_kind::forge), {}, {}, 0));
        // the last quest counts even against a full box
        const user_data::smithy_recipe late(materials, {}, last_quest, data_structures::step_kind::forge);
        CHECK(!user_data::is_shown(late, {1, 2, 3}, {{1, 9}, {2, 9}, {3, 9}}, 13));
        CHECK(user_data::is_shown(late, {}, {}, 14));
    }

    void owned_and_sold_gear_is_in_reach(const std::filesystem::path& database) {
        using search_logic::hunter_sex;
        const user_data::loaded_game game = user_data::loaded_game::load(database);
        struct hunter {
            std::vector<user_data::owned_material> materials{};
            std::vector<user_data::owned_decoration> decorations{};
            std::vector<user_data::owned_armor> armor{};
            std::vector<std::string> obtained{};
            int level = 0;
        };
        const auto out_of = [&](const hunter& one, const hunter_sex sex = hunter_sex::male) {
            return user_data::find_out_of_reach(game, user_data::owned_list(one.materials, one.decorations, one.armor, {}, 0, sex, user_data::hunter_progress(one.obtained, one.level)), sex);
        };
        const auto lacks_piece = [](const user_data::out_of_reach& out, const std::string& name) { return std::ranges::contains(out.get_pieces(), name); };
        const auto lacks_jewel = [](const user_data::out_of_reach& out, const std::string& name) { return std::ranges::contains(out.get_decorations(), name); };

        const user_data::out_of_reach fresh = out_of({});
        CHECK(lacks_piece(fresh, "Velociprey Helm S") && lacks_piece(fresh, "Silver Metal Boots") && lacks_piece(fresh, "Pink Metal Boots") && lacks_jewel(fresh, "Attack Jewel"));
        // always shown and always sold
        CHECK(!lacks_piece(fresh, "Chain Helm") && !lacks_piece(fresh, "Leather Helm"));
        // one key material had once, or typed on the owned page
        CHECK(!lacks_piece(out_of({.obtained = {"Velociprey Scle+"}}), "Velociprey Helm S"));
        CHECK(!lacks_piece(out_of({.materials = {{"Velociprey Scle+", 1}}}), "Velociprey Helm S"));
        CHECK(lacks_piece(out_of({.materials = {{"Carbalite Ore", 9}}}), "Velociprey Helm S"));
        CHECK(!lacks_jewel(out_of({.obtained = {"Suiko Jewel"}}), "Attack Jewel"));
        // the piece itself, of its type only
        CHECK(!lacks_piece(out_of({.armor = {{1, "Velociprey Helm S", 0}}}), "Velociprey Helm S"));
        CHECK(lacks_piece(out_of({.armor = {{2, "Velociprey Helm S", 0}}}), "Velociprey Helm S"));
        CHECK(!lacks_jewel(out_of({.decorations = {{"Attack Jewel", 1, 0}}}), "Attack Jewel"));
        CHECK(!lacks_jewel(out_of({.decorations = {{"Attack Jewel", 0, 1}}}), "Attack Jewel"));
        // the Felyne sells it from the second stage on, some pieces to women only
        CHECK(lacks_piece(out_of({.level = 3}), "Silver Metal Boots") && !lacks_piece(out_of({.level = 4}), "Silver Metal Boots"));
        CHECK(lacks_piece(out_of({.level = 14}), "Pink Metal Boots") && !lacks_piece(out_of({.level = 4}, hunter_sex::female), "Pink Metal Boots"));
        CHECK(std::ranges::is_sorted(fresh.get_pieces()) && std::ranges::is_sorted(fresh.get_decorations()));

        CHECK(throws([&] { (void) user_data::find_out_of_reach(game, user_data::owned_list({}, {}, {}, {}), hunter_sex::male); }));
    }

    void owned_from_rejects_unknown_piece(const std::filesystem::path& database) {
        const user_data::loaded_game game = user_data::loaded_game::load(database);
        fake_unlocked save;
        save.equipment(0, 0, 1, 60000, 0);
        const save_game::hunter_block hunter = save_game::hunters_of(save.save()).at(0);
        CHECK(reason_of([&] { (void) save_game::owned_from(hunter, game); }) == save_game::save_error::reason::unknown_equipment);
        fake_unlocked weapon;
        weapon.equipment(0, 0, 5, 60000, 0);
        CHECK(reason_of([&] { (void) save_game::owned_from(save_game::hunters_of(weapon.save()).at(0), game); }) == save_game::save_error::reason::unknown_equipment);
        fake_unlocked kind;
        kind.equipment(0, 0, 7, 1, 0);
        CHECK(reason_of([&] { (void) save_game::owned_from(save_game::hunters_of(kind.save()).at(0), game); }) == save_game::save_error::reason::unknown_equipment);
    }

    bool same_hunter(const save_game::hunter_block& left, const save_game::hunter_block& right) {
        const auto entry_fields = [](const save_game::box_entry& entry) {
            return std::make_tuple(entry.get_kind(), entry.get_id(), entry.get_field4(), entry.get_decorations());
        };
        return left.get_slot() == right.get_slot() && left.get_name() == right.get_name() && left.get_money() == right.get_money() && left.get_sex() == right.get_sex() &&
               left.get_level() == right.get_level() && left.get_obtained() == right.get_obtained() && left.get_item_box() == right.get_item_box() &&
               left.get_pouch() == right.get_pouch() && std::ranges::equal(left.get_equipment(), right.get_equipment(), {}, entry_fields, entry_fields);
    }

    // the made up save unlocks to its hunters, and the owned lists name what they hold
    void made_up_save_round_trips(const std::filesystem::path& database) {
        const user_data::loaded_game game = user_data::loaded_game::load(database);
        const std::vector<save_game::hunter_block> sample = save_game_test::sample_hunters(game);
        const std::string file = save_game_test::made_up_save(sample, game.get_save_cipher());
        const std::optional<save_game::save_error::reason> refused = reason_of([&] { (void) save_game::unlock(file, game.get_save_cipher()); });
        CHECK(refused == std::nullopt);
        if (refused) {
            return;
        }
        const save_game::unlocked_save unlocked = save_game::unlock(file, game.get_save_cipher());
        CHECK(unlocked.get_region() == save_game::region::western);
        const std::vector<save_game::hunter_block> hunters = save_game::hunters_of(unlocked);
        CHECK(sample.size() == 3 && hunters.size() == 3);
        if (sample.size() != 3 || hunters.size() != 3) {
            return;
        }
        for (std::size_t slot = 0; slot < 3; slot++) {
            CHECK(same_hunter(hunters.at(slot), sample.at(slot)));
        }
        CHECK(std::ranges::any_of(hunters.at(0).get_name(), [](const char c) { return static_cast<unsigned char>(c) >= 0x80; }));
        CHECK(!hunters.at(1).get_name().empty() && hunters.at(2).get_name().empty());

        // the first hunter has a material in the pouch only
        const user_data::owned_list first = save_game::owned_from(hunters.at(0), game);
        CHECK(first.get_materials().size() == 1 && first.get_armor().empty() && first.get_weapons().empty() && first.get_decorations().empty());
        CHECK(first.get_money() == sample.at(0).get_money() && sample.at(0).get_money() != sample.at(1).get_money());
        // the first hunter is female, the second male, as the save tells
        CHECK(first.get_sex() == search_logic::hunter_sex::female && first.get_money() == 4834);

        // the second has a piece of each type, a decoration in the box and on a piece, a material in the box and the pouch, the first weapon of each class
        const user_data::owned_list second = save_game::owned_from(hunters.at(1), game);
        CHECK(second.get_sex() == search_logic::hunter_sex::male && second.get_money() == 242842);
        std::set<int> types;
        for (const user_data::owned_armor& piece : second.get_armor()) {
            types.insert(piece.get_type());
            CHECK(piece.get_level() == 0);
        }
        CHECK(second.get_armor().size() == 5 && types == (std::set<int>{1, 2, 3, 4, 5}));
        CHECK(hunters.at(1).get_item_box().size() == 2 && hunters.at(1).get_pouch().size() == 1);
        if (hunters.at(1).get_item_box().size() != 2 || hunters.at(1).get_pouch().size() != 1) {
            return;
        }
        const auto [material, in_box] = hunters.at(1).get_item_box().at(0);
        const auto [decoration, decorations_in_box] = hunters.at(1).get_item_box().at(1);
        CHECK(second.get_materials().size() == 1 && second.get_materials().at(0).get_name() == game.item_name(material) &&
              second.get_materials().at(0).get_count() == in_box + hunters.at(1).get_pouch().at(0).second);
        CHECK(second.get_decorations().size() == 1 && second.get_decorations().at(0).get_name() == game.item_name(decoration) &&
              second.get_decorations().at(0).get_in_box() == decorations_in_box && second.get_decorations().at(0).get_attached() == 1);
        std::set<data_structures::weapon_class> classes;
        for (const data_structures::weapon& weapon : game.get_weapons().get_weapons()) {
            if (game.weapon_game_index(weapon.get_id())) {
                classes.insert(weapon.get_class());
            }
        }
        CHECK(second.get_weapons().size() == classes.size() && classes.size() == 11);
        // the first light bowgun at stage 1 with a long barrel
        const auto barrel = std::ranges::count_if(second.get_weapons(), [](const user_data::owned_weapon& weapon) {
            return weapon.get_bowgun() && weapon.get_bowgun()->get_stage() == 1 && weapon.get_bowgun()->has(data_structures::bowgun_attachment::long_barrel);
        });
        CHECK(barrel == 1);

        const user_data::owned_list third = save_game::owned_from(hunters.at(2), game);
        CHECK(third.get_armor().empty() && third.get_weapons().empty() && third.get_materials().empty() && third.get_decorations().empty());
    }

    void bowgun_state_from_field() {
        using data_structures::bowgun_attachment;
        using data_structures::weapon_class;
        const data_structures::bowgun_state light = save_game::bowgun_state_of(0x21, weapon_class::light_bowgun);
        CHECK(light.get_stage() == 1 && light.get_attachments() == std::set<bowgun_attachment>{bowgun_attachment::long_barrel});
        const data_structures::bowgun_state scoped = save_game::bowgun_state_of(0x54, weapon_class::light_bowgun);
        CHECK(scoped.get_stage() == 4 && scoped.get_attachments() == (std::set<bowgun_attachment>{bowgun_attachment::zoom_scope, bowgun_attachment::silencer}));
        const data_structures::bowgun_state heavy = save_game::bowgun_state_of(0x21, weapon_class::heavy_bowgun);
        CHECK(heavy.get_stage() == 1 && heavy.get_attachments() == std::set<bowgun_attachment>{bowgun_attachment::power_barrel});
        const data_structures::bowgun_state shield = save_game::bowgun_state_of(0xC2, weapon_class::heavy_bowgun);
        CHECK(shield.get_stage() == 2 && shield.get_attachments() == (std::set<bowgun_attachment>{bowgun_attachment::zoom_scope, bowgun_attachment::shield}));
        // stage 5 and the silencer with the long barrel are no state of the game
        CHECK(reason_of([] { (void) save_game::bowgun_state_of(0x05, weapon_class::light_bowgun); }) == save_game::save_error::reason::damaged);
        CHECK(reason_of([] { (void) save_game::bowgun_state_of(0x31, weapon_class::light_bowgun); }) == save_game::save_error::reason::damaged);
    }

    void save_cipher_from_iso(const std::filesystem::path& iso_path) {
        const iso::iso_image image(iso_path);
        const game::save_cipher cipher = game::read_save_cipher(image.file("/PSP_GAME/SYSDIR/EBOOT.BIN"), image.file("/FUC/PRELOAD.BIN"));
        for (const game::region_keys* keys : {&cipher.japan, &cipher.western}) {
            CHECK(keys->psp_key.size() == 16);
            CHECK(keys->salt.size() == 20);
            CHECK(std::ranges::all_of(keys->salt, [](const char c) { return c >= 0x20 && c < 0x7F; }));
        }
        CHECK(cipher.japan.psp_key != cipher.western.psp_key);
        std::set<char> table(cipher.decode_table.begin(), cipher.decode_table.end());
        CHECK(cipher.decode_table.size() == 256 && table.size() == 256);
        CHECK(cipher.seed_default_low == 0x215F && cipher.seed_default_high == 0xDFA3);
        CHECK(cipher.multiplier_low == 0x215F && cipher.multiplier_high == 0xDFA3);
        CHECK(cipher.modulus_low == 0xFF8F && cipher.modulus_high == 0xFFEF);
    }
}

// removes the files of the run and reports, 1 when a check failed
int finish() {
    std::filesystem::remove_all(run_directory);
    std::cout << checks - failures << "/" << checks << " checks passed\n";
    if (failures > 0) {
        std::cerr << failures << " check(s) failed\n";
        return 1;
    }
    return 0;
}

// ctest reads this exit code as a skipped test
constexpr int SKIPPED = 77;

using fight_name = std::optional<std::string>;

fights::fight_queue three_fights(const bool paused = false) {
    return {{"A", "B", "C"}, 5, paused};
}

void fights_go_by_name() {
    fights::fight_queue queue = three_fights();
    CHECK(queue.wanted({}) == "A" && queue.wanted("A") == "A");
    queue.finish("A");
    CHECK(queue.wanted("A") == "B");
    queue.finish("B");
    queue.finish("C");
    CHECK(queue.wanted({}) == fight_name() && queue.is_over());
}

// told by the game data, which another program may have changed
void waiting_fights_follow_the_game_data() {
    fights::fight_queue queue = three_fights();
    queue.fail("B", "why");
    queue.follow({"B", "C", "D"}); // A is done, D is not any more
    CHECK(queue.wanted({}) == "C" && queue.is_waiting("D") && !queue.is_waiting("A") && !queue.is_waiting("B"));
    CHECK(queue.get_done() == 2 && queue.get_failed().size() == 1);
    queue.follow({"D"});
    CHECK(queue.wanted({}) == "D" && queue.get_failed().empty() && queue.get_done() == 4);
    // one that failed comes back too when it was not there at the start
    queue.fail("D", "why");
    queue.retry();
    CHECK(queue.wanted({}) == "D");
    queue.choose("D");
    queue.follow({});
    CHECK(queue.wanted({}) == fight_name() && queue.is_over());
}

void the_chosen_one_interrupts() {
    fights::fight_queue queue = three_fights();
    queue.choose("C");
    CHECK(queue.wanted("A") == "C" && queue.wanted("C") == "C");
    queue.finish("C");
    CHECK(queue.wanted({}) == "A");
    // the last choice counts, the one before it is next
    queue = three_fights();
    queue.choose("B");
    queue.choose("C");
    CHECK(queue.wanted("B") == "C");
    queue.finish("C");
    CHECK(queue.wanted({}) == "B");
}

void a_clicked_one_waits_for_the_running() {
    fights::fight_queue queue = three_fights();
    queue.move_to_front("C");
    CHECK(queue.wanted("A") == "A");
    queue.finish("A");
    CHECK(queue.wanted({}) == "C");
    queue.move_to_front("A"); // done already
    CHECK(queue.wanted({}) == "C" && queue.get_waiting() == 2);
}

void a_pause_stops_all() {
    fights::fight_queue queue = three_fights();
    queue.pause();
    CHECK(queue.is_paused() && queue.wanted("A") == fight_name() && queue.wanted({}) == fight_name());
    queue.move_to_front("B");
    CHECK(queue.wanted({}) == fight_name());
    queue.resume();
    CHECK(!queue.is_paused() && queue.wanted({}) == "B");
}

void a_choice_in_a_pause_runs_alone() {
    fights::fight_queue queue = three_fights(true);
    queue.choose("C");
    CHECK(queue.wanted({}) == "C" && queue.is_paused());
    queue.finish("C");
    CHECK(queue.wanted({}) == fight_name());
}

void a_pause_ends_a_lone_one() {
    fights::fight_queue queue = three_fights(true);
    queue.choose("C");
    queue.pause();
    CHECK(queue.wanted("C") == fight_name());
    queue.resume();
    CHECK(queue.wanted({}) == "C");
    // without a monster nothing is urgent
    queue = three_fights(true);
    queue.choose("C");
    queue.choose({});
    CHECK(queue.wanted("C") == fight_name());
}

void the_remembered_one_waits_in_a_pause() {
    fights::fight_queue queue = three_fights(true);
    queue.remember("C");
    CHECK(queue.wanted({}) == fight_name());
    queue.resume();
    CHECK(queue.wanted({}) == "C");
}

void the_same_choice_is_no_new_one() {
    fights::fight_queue queue = three_fights(true);
    queue.remember("C");
    queue.choose("C");
    CHECK(queue.wanted({}) == fight_name());
    queue.choose("B");
    queue.pause();
    queue.choose("B");
    CHECK(queue.wanted({}) == fight_name());
}

void a_finished_choice_runs_nothing() {
    fights::fight_queue queue = three_fights(true);
    queue.choose("done before");
    CHECK(queue.wanted({}) == fight_name());
    queue = three_fights();
    queue.choose("done before");
    CHECK(queue.wanted("A") == "A");
}

void a_failed_one_is_skipped() {
    fights::fight_queue queue = three_fights();
    queue.choose("B");
    queue.fail("B", "why");
    CHECK(queue.wanted({}) == "A" && queue.get_failed().at("B") == "why" && !queue.is_waiting("B"));
    queue.finish("A");
    queue.finish("C");
    CHECK(queue.wanted({}) == fight_name() && !queue.is_over());
    queue.retry();
    CHECK(queue.wanted({}) == "B" && queue.get_failed().empty());
    // several come back by name, before the others
    queue = three_fights();
    queue.fail("B", "why");
    queue.fail("A", "why");
    queue.retry();
    CHECK(queue.wanted({}) == "A");
    queue.finish("A");
    CHECK(queue.wanted({}) == "B");
}

void the_fights_are_counted() {
    fights::fight_queue queue = three_fights();
    CHECK(queue.get_done() == 2 && queue.get_all() == 5 && queue.get_waiting() == 3);
    queue.finish("A");
    queue.fail("B", "why");
    CHECK(queue.get_done() == 3 && queue.get_waiting() == 1);
}

void the_time_is_told_after_three() {
    using namespace std::chrono_literals;
    fights::fight_pace pace;
    pace.add(2s);
    pace.add(4s);
    CHECK(!pace.left(10));
    pace.add(6s);
    CHECK(pace.left(10) == 40s && pace.left(0) == 0s);
}

user_data::weapon_damage damage_of(const user_data::loaded_game& game, const std::string& weapon, const user_data::target& monster) {
    return user_data::damage_with_skills(game.weapon_stats_of(game.get_weapons().find(weapon)->get_id()), {}, {}, monster, game.get_moves());
}

void a_game_without_fights_loads(const std::filesystem::path& database) {
    const std::filesystem::path file = fresh_directory("without-fights") / "game.sqlite3";
    test_support::copy_without_fights(database, file);
    const user_data::monster_list whole = user_data::monster_list::load(database);
    const user_data::loaded_game game = user_data::loaded_game::load(file);
    const std::vector<user_data::target>& later = game.get_monsters();
    CHECK(whole.not_simulated().empty());
    CHECK(later.size() == 59 && whole.get().size() == 59);
    CHECK(game.get_monster_list()->not_simulated().size() == 59);
    for (std::size_t place = 0; place < later.size(); place++) {
        const user_data::target& before = later.at(place);
        const user_data::target& after = whole.get().at(place);
        CHECK(before.get_name() == after.get_name() && before.get_icon() == after.get_icon() && before.get_parts().size() == after.get_parts().size());
        CHECK(!before.is_simulated() && after.is_simulated());
        const auto ranks = [](const user_data::target& one) {
            std::vector<std::pair<user_data::hunt_rank, int>> out;
            for (const user_data::rank_effect& rank : one.get_ranks()) {
                out.emplace_back(rank.get_rank(), rank.get_health());
            }
            return out;
        };
        CHECK(ranks(before) == ranks(after));
    }
    CHECK(user_data::target::none().is_simulated());
}

void a_finished_monster_is_simulated(const std::filesystem::path& database) {
    const std::filesystem::path file = fresh_directory("one-fight") / "game.sqlite3";
    test_support::copy_without_fights(database, file);
    test_support::finish_fights_of("Rathian", database, file);
    const user_data::loaded_game game = user_data::loaded_game::load(database);
    const user_data::monster_list later = user_data::monster_list::load(file);
    CHECK(later.not_simulated().size() == 58 && !std::ranges::contains(later.not_simulated(), std::string("Rathian")));
    const user_data::hunted_monster hunted("Rathian", user_data::hunt_rank::high);
    CHECK(later.target_of(hunted).is_simulated());
    for (const std::string weapon : {"Rusted Sword", "Hunter's Bow I"}) {
        const double expected = damage_of(game, weapon, game.target_of(hunted)).get_plain().get_total();
        CHECK(expected > 0 && damage_of(game, weapon, later.target_of(hunted)).get_plain().get_total() == expected);
    }
}

void no_damage_without_fights(const std::filesystem::path& database) {
    const std::filesystem::path file = fresh_directory("no-fights") / "game.sqlite3";
    test_support::copy_without_fights(database, file);
    const user_data::loaded_game game = user_data::loaded_game::load(file);
    CHECK(damage_of(game, "Rusted Sword", game.monster_named(std::nullopt)).get_plain().get_total() > 0);
    bool refused = false;
    try {
        static_cast<void>(damage_of(game, "Rusted Sword", game.monster_named("Rathian")));
    }
    catch (const std::invalid_argument&) {
        refused = true;
    }
    CHECK(refused);
}

namespace {
    using user_data::reference_kind;
    using user_data::reference_place;
    using user_data::reference_subject;

    void history_goes_back_and_forward() {
        const reference_subject a(reference_kind::material, 1);
        const reference_subject b(reference_kind::weapon, 1);
        const reference_subject c(reference_kind::armor, 2);
        const reference_subject d(reference_kind::decoration, 3);
        user_data::reference_history history;
        CHECK(!history.can_go_back() && !history.can_go_forward() && !history.back().has_value() && !history.forward().has_value());
        history.visit(a);
        CHECK(!history.can_go_back() && !history.can_go_forward());
        history.visit(b);
        history.visit(c);
        CHECK(history.back() == reference_place(b));
        CHECK(history.can_go_back() && history.can_go_forward());
        CHECK(history.forward() == reference_place(c));
        CHECK(!history.can_go_forward() && !history.forward().has_value());
        CHECK(history.back() == reference_place(b) && history.back() == reference_place(a));
        CHECK(!history.can_go_back() && !history.back().has_value());
        // a new way from the middle forgets the old one
        CHECK(history.forward() == reference_place(b));
        history.visit(d);
        CHECK(!history.can_go_forward() && history.back() == reference_place(b) && history.forward() == reference_place(d));
        history.clear();
        CHECK(!history.can_go_back() && !history.can_go_forward() && !history.back().has_value());
    }

    void history_keeps_the_scroll() {
        const reference_subject a(reference_kind::material, 1);
        const reference_subject b(reference_kind::material, 2);
        user_data::reference_history history;
        history.keep_scroll(50);
        history.visit(a);
        history.keep_scroll(120);
        history.visit(b);
        history.keep_scroll(7);
        CHECK(history.back() == reference_place(a, 120) && history.forward() == reference_place(b, 7));
    }

    void history_ignores_the_same_subject() {
        const reference_subject a(reference_kind::material, 1);
        const reference_subject b(reference_kind::material, 2);
        user_data::reference_history history;
        history.visit(a);
        history.keep_scroll(9);
        history.visit(a);
        CHECK(!history.can_go_back());
        history.visit(b);
        CHECK(history.back() == reference_place(a, 9));
        // also what lies ahead stays
        history.visit(a);
        CHECK(history.can_go_forward());
    }

    void history_keeps_what_was_looked_for() {
        const reference_subject ore(reference_kind::material, 1);
        const reference_subject zone(reference_kind::zone, 2);
        user_data::reference_history history;
        history.visit(ore);
        history.visit(zone, {ore});
        history.keep_scroll(30);
        // the whole zone is another place
        history.visit(zone);
        CHECK(history.back() == reference_place(zone, 30, {ore}) && history.back() == reference_place(ore));
        CHECK(history.forward() == reference_place(zone, 30, {ore}) && history.forward() == reference_place(zone));
    }

    std::set<std::string> names_of(const std::vector<const user_data::reference_entry*>& entries) {
        std::set<std::string> names;
        std::ranges::transform(entries, std::inserter(names, names.end()), &user_data::reference_entry::get_name);
        return names;
    }

    std::set<std::string> names_of(const std::vector<user_data::reference_entry>& entries) {
        std::set<std::string> names;
        for (const user_data::reference_entry& entry : entries) {
            names.insert(entry.get_name());
        }
        return names;
    }

    user_data::creature_part part_letting(const int fire, const int water, const int ice, const int thunder, const int dragon) {
        return {0, user_data::target_part(10, 10, 10, fire, water, ice, thunder, dragon)};
    }

    void weakest_elements_of_a_tie() {
        using enum user_data::weapon_attribute;
        const std::vector parts = {part_letting(10, 35, 5, 0, 0), part_letting(5, 0, 0, 35, 20)};
        CHECK(user_data::weakest_elements(parts) == (std::vector{water, thunder}));
        const std::vector<std::pair<user_data::weapon_attribute, int>> all = {{water, 35}, {thunder, 35}, {dragon, 20}, {fire, 10}, {ice, 5}};
        CHECK(user_data::elements_by_weakness(parts) == all);
    }

    void no_weakness_without_elements() {
        CHECK(user_data::weakest_elements({part_letting(0, 0, 0, 0, 0)}).empty());
        CHECK(user_data::weakest_elements({}).empty() && user_data::elements_by_weakness({}).size() == 5);
    }

    void rank_filter_shows_the_first_quests_as_low() {
        using user_data::guide_rank;
        using user_data::rank_filter;
        const std::array filters = {rank_filter::all, rank_filter::low, rank_filter::high, rank_filter::g, rank_filter::treasure, rank_filter::training};
        // for every rank the only choice besides all that shows it
        const std::vector<std::pair<guide_rank, rank_filter>> expected = {{guide_rank::first, rank_filter::low}, {guide_rank::low, rank_filter::low}, {guide_rank::high, rank_filter::high}, {guide_rank::g, rank_filter::g}, {guide_rank::treasure, rank_filter::treasure}, {guide_rank::training, rank_filter::training}};
        for (const auto& [rank, own] : expected) {
            for (const rank_filter filter : filters) {
                CHECK(user_data::shows(filter, rank) == (filter == rank_filter::all || filter == own));
            }
        }
        for (const rank_filter filter : filters) {
            CHECK(user_data::shows(filter, std::nullopt));
        }
    }

    // every row of the tables has one source at its item, and the other way round
    void sources_and_rewards_agree(const std::filesystem::path& file) {
        const user_data::reference_book book = user_data::reference_book::load(file);
        const common::sqlite_database database = common::sqlite_database::open_read_only(file);
        using row = std::tuple<user_data::source_way, int, int, int, std::optional<int>, int>; // item, quest, amount, chance, number of the reward
        std::multiset<row> expected;
        common::sqlite_statement rewards = database.prepare("SELECT I.ITEM_ID, R.QUEST_ID, I.AMOUNT, I.CHANCE, R.POSITION FROM QUEST_REWARD R JOIN CHANCE_LIST_ITEM I ON I.LIST_ID = R.LIST_ID");
        while (rewards.step()) {
            expected.emplace(user_data::source_way::reward, rewards.column_int(0), rewards.column_int(1), rewards.column_int(2), rewards.column_int(3), rewards.column_int(4));
        }
        common::sqlite_statement supplies = database.prepare("SELECT ITEM_ID, QUEST_ID, SUM(AMOUNT) FROM QUEST_SUPPLY GROUP BY QUEST_ID, ITEM_ID");
        while (supplies.step()) {
            expected.emplace(user_data::source_way::supply, supplies.column_int(0), supplies.column_int(1), supplies.column_int(2), std::nullopt, 0);
        }
        std::multiset<row> found;
        std::set<int> quests;
        common::sqlite_statement items = database.prepare("SELECT ID FROM ITEM");
        while (items.step()) {
            for (const user_data::material_source& one : book.sources_of(items.column_int(0))) {
                if (one.get_way() > user_data::source_way::supply) {
                    continue;
                }
                CHECK(one.get_from().get_kind() == reference_kind::quest && one.get_rank() == book.quest(one.get_from().get_id()).get_sign().get_rank());
                found.emplace(one.get_way(), items.column_int(0), one.get_from().get_id(), one.get_amount(), one.get_chance(), one.get_detail());
                quests.insert(one.get_from().get_id());
            }
        }
        CHECK(found == expected && quests.size() == 502);
    }

    // every row the monsters give in the ranks a hunter keeps it, once from each side
    void sources_and_carves_agree(const std::filesystem::path& file) {
        const user_data::reference_book book = user_data::reference_book::load(file);
        const common::sqlite_database database = common::sqlite_database::open_read_only(file);
        using row = std::tuple<int, int, std::string, std::string, int, std::optional<int>>; // item, monster, rank, way, amount, chance
        const std::vector<std::string> ranks = {"first", "low", "high", "g", "treasure", "training"};
        std::multiset<row> expected;
        common::sqlite_statement rows = database.prepare("SELECT I.ITEM_ID, G.CREATURE_ID, G.RANK, G.WAY, I.AMOUNT, I.CHANCE FROM (SELECT CREATURE_ID, RANK, 'carve' WAY, LIST_ID FROM CARVE UNION ALL"
                                                         " SELECT CREATURE_ID, RANK, CASE WHEN BREAK IS NULL THEN 'capture' ELSE 'break' END, LIST_ID FROM CREATURE_REWARD) G JOIN CHANCE_LIST_ITEM I ON I.LIST_ID = G.LIST_ID"
                                                         " WHERE G.RANK NOT IN ('treasure', 'training')");
        while (rows.step()) {
            expected.emplace(rows.column_int(0), rows.column_int(1), rows.column_text(2), rows.column_text(3), rows.column_int(4), rows.column_int(5));
        }
        std::multiset<row> found;
        common::sqlite_statement items = database.prepare("SELECT ID FROM ITEM");
        while (items.step()) {
            for (const user_data::material_source& one : book.sources_of(items.column_int(0))) {
                if (one.get_way() < user_data::source_way::carve || one.get_way() > user_data::source_way::broken_part) {
                    continue;
                }
                const user_data::creature_gain& gain = book.creature(one.get_from().get_id()).get_gains().at(static_cast<std::size_t>(one.get_detail()));
                CHECK(gain.get_rank() == one.get_rank() && one.get_from() == book.subject_of_creature(one.get_from().get_id()));
                const std::string way = one.get_way() == user_data::source_way::carve ? "carve" : one.get_way() == user_data::source_way::capture ? "capture" : "break";
                found.emplace(items.column_int(0), one.get_from().get_id(), ranks.at(static_cast<std::size_t>(*one.get_rank())), way, one.get_amount(), one.get_chance());
            }
        }
        CHECK(found == expected && found.size() == 3084);
    }

    // the fights take the health of one of the quests of the rank
    void health_is_a_range(const std::filesystem::path& file) {
        using user_data::guide_rank;
        const user_data::reference_book book = user_data::reference_book::load(file);
        const common::sqlite_database database = common::sqlite_database::open_read_only(file);
        const std::vector<std::set<guide_rank>> ranks = {{guide_rank::first, guide_rank::low}, {guide_rank::high}, {guide_rank::g}};
        common::sqlite_statement rows = database.prepare("SELECT MONSTER_ID, RANK, HEALTH FROM MONSTER_RANK");
        int checked = 0;
        while (rows.step()) {
            const std::set<guide_rank>& of_rank = ranks.at(static_cast<std::size_t>(rows.column_int(1) - 1));
            const int health = rows.column_int(2);
            CHECK(std::ranges::any_of(book.creature(rows.column_int(0)).get_healths(), [&](const user_data::health_range& range) {
                return of_rank.contains(range.get_rank()) && range.get_least() <= health && health <= range.get_most();
            }));
            checked++;
        }
        CHECK(checked > 100);
    }

    void a_monster_page_tells_what_the_game_has(const std::filesystem::path& file) {
        const user_data::reference_book book = user_data::reference_book::load(file);
        const user_data::creature_page& rathalos = book.creature(11);
        using user_data::guide_rank;
        CHECK(rathalos.get_name() == "Rathalos" && rathalos.get_type() == "Flying Wyvern" && rathalos.is_large() && rathalos.get_parts().size() == 7);
        const std::vector<user_data::health_range>& healths = rathalos.get_healths();
        CHECK(std::ranges::contains(healths, user_data::health_range(guide_rank::high, 1920, 4320)) && std::ranges::contains(healths, user_data::health_range(guide_rank::g, 3200, 6080)));
        CHECK(user_data::weakest_elements(rathalos.get_parts()) == std::vector{user_data::weapon_attribute::ice});
        CHECK(rathalos.get_statuses().size() == 4 && rathalos.get_statuses().front().get_kind() == user_data::ailment::poison);
        // the head, the wings and the tail
        using user_data::creature_break;
        using user_data::hit_need;
        CHECK(rathalos.get_breaks() == (std::vector{creature_break(0, 2, {}, std::nullopt, false, false), creature_break(5, 1, {}, std::nullopt, false, false), creature_break(4, 1, {hit_need::cut}, std::nullopt, false, true)}));
        CHECK(book.quest(3009).get_type() == user_data::quest_type::hunting && book.quest(4001).get_type() == user_data::quest_type::treasure);
        CHECK(book.quest(108).get_targets() == std::vector{user_data::quest_target(11, 1)} && book.quest(4001).get_targets().empty());
        const auto has_rathalos = [&](const int id) { return std::ranges::contains(book.quest(id).get_creatures(), 11, &user_data::quest_creature::get_creature_id); };
        CHECK(std::ranges::contains(rathalos.get_quests(), 108) && std::ranges::all_of(rathalos.get_quests(), has_rathalos));
        // the breaks of one part have numbers, the only one has none
        const auto numbers_of = [&](const int monster) {
            std::vector<int> out;
            for (const user_data::creature_gain& gain : book.creature(monster).get_gains()) {
                if (gain.get_way() == user_data::gain_way::broken_part && gain.get_rank() == guide_rank::high) {
                    out.push_back(gain.get_number());
                }
            }
            return out;
        };
        CHECK(numbers_of(11) == (std::vector{0, 0}));
        CHECK(numbers_of(2) == (std::vector{1, 2, 3, 0, 0}));
        for (const auto& [id, page] : book.get_creatures()) {
            const std::size_t names = user_data::body_parts_of(id).size();
            // a Shen Gaoren has a seventh part nobody named yet
            CHECK(id == 55 || page.get_parts().size() == 1 || std::ranges::all_of(page.get_parts(), [&](const user_data::creature_part& part) { return static_cast<std::size_t>(part.get_number()) < names; }));
            CHECK(!page.get_healths().empty() && !page.get_quests().empty());
        }
    }

    void quests_of(const user_data::reference_book& book, const int item, const user_data::source_way way, std::set<int>& out) {
        for (const user_data::material_source& one : book.sources_of(item)) {
            if (one.get_way() == way) {
                out.insert(one.get_from().get_id());
            }
        }
    }

    void rathalos_plate_comes_from_four_quests(const std::filesystem::path& file) {
        const user_data::loaded_game game = user_data::loaded_game::load(file);
        const user_data::reference_book book = user_data::reference_book::load(file);
        std::set<int> quests;
        quests_of(book, *game.find_item("Rathalos Plate"), user_data::source_way::reward, quests);
        CHECK(quests == (std::set<int>{2214, 2234, 11211, 11213}));
        CHECK(book.facts_of(*game.find_item("Rathalos Plate")) == user_data::item_facts(5, 99, 48500, 4850, 0));
        CHECK(book.facts_of(*game.find_item("Khezu Whelp")) == user_data::item_facts(5, 1, 4000, 400, 400));
        CHECK(book.sources_of(-1).empty());
        const user_data::quest_page& giadrome = book.quest(10104);
        CHECK(giadrome.get_texts().get_client() == "Pokke Village Chief" && giadrome.get_terms().get_minutes() == 50 && giadrome.get_terms().get_requirement().empty());
        // four stacks of the box are one row
        CHECK(book.quest(108).get_supplies().front() == user_data::supply_row(*game.find_item("Map"), 4));
        CHECK(giadrome.get_sign() == user_data::quest_sign(user_data::quest_giver::village, user_data::guide_rank::low, 2));
    }

    void zones_are_read(const std::filesystem::path& file) {
        const user_data::loaded_game game = user_data::loaded_game::load(file);
        const user_data::reference_book book = user_data::reference_book::load(file);
        using user_data::gather_share;
        using user_data::gather_way;
        using user_data::guide_rank;
        const user_data::zone_page& hills = book.zone(2);
        CHECK(hills.get_name() == "Frst&Hills(Day)" && hills.get_points().size() == 48 && hills.get_picture().get_pixels().size() == 160 * 160 * 4 && hills.label_of(0) == 0);
        CHECK(book.zone(13).get_name() == "Tower 1" && book.zone(14).get_name() == "Tower 2" && book.zone(15).get_name() == "Tower 3");
        CHECK(book.zone(14).label_of(3) == 6 && book.zone(15).label_of(3) == 10 && book.zone(15).label_of(10) == 9);
        CHECK(book.zone(10).get_points().empty() && !book.zone(10).get_creatures().empty());
        // the areas come as they are numbered on the picture, the hidden one last
        const std::vector<gather_share> snow = book.zone(11).shares_in(guide_rank::high);
        CHECK(book.zone(11).label_of(snow.front().get_area()) == 1 && !book.zone(11).label_of(snow.back().get_area()));
        CHECK(book.zone(6).label_of(book.zone(6).shares_in(guide_rank::high).front().get_area()) == 0);
        int training_changes = 0;
        for (const auto& [id, zone] : book.get_zones()) {
            CHECK(!zone.get_quests().empty() && zone.get_picture().get_width() == (id == 14 || id == 15 ? 320 : 160));
            for (const int quest : zone.get_quests()) {
                CHECK(book.quest(quest).get_zone_id() == id);
                const std::vector<gather_share> changed = zone.shares_of(book.quest(quest).get_changes());
                CHECK(changed.empty() == book.quest(quest).get_changes().empty());
                training_changes += !changed.empty() && book.quest(quest).get_sign().get_rank() == guide_rank::training ? 1 : 0;
            }
            for (const user_data::quest_creature& one : book.quest(zone.get_quests().front()).get_creatures()) {
                CHECK(std::ranges::contains(zone.get_creatures(), one.get_creature_id(), &user_data::zone_creature::get_creature_id));
            }
        }
        CHECK(training_changes == 1);
        const common::sqlite_database database = common::sqlite_database::open_read_only(file);
        const auto stands_at = [](const user_data::picture_spot& spot, const common::sqlite_statement& row, const int column) {
            return spot.get_x() == row.column_double(column) && spot.get_y() == row.column_double(column + 1);
        };
        std::size_t apart = 0;
        common::sqlite_statement points = database.prepare("SELECT MAP_ID, ID, X, Y FROM GATHER_POINT");
        while (points.step()) {
            CHECK(stands_at(book.zone(points.column_int(0)).point(points.column_int(1)).get_spot(), points, 2));
            apart += points.column_double(2) != points.column_double(3) ? 1 : 0;
        }
        CHECK(apart > 500);
        // a monster stands where one of its quests has it
        std::set<std::tuple<int, int, int, double, double>> places;
        common::sqlite_statement standing = database.prepare("SELECT Q.MAP_ID, M.CREATURE_ID, M.AREA, M.PICTURE_X, M.PICTURE_Y FROM QUEST_MONSTER M JOIN QUESTS Q ON Q.ID = M.QUEST_ID");
        while (standing.step()) {
            places.emplace(standing.column_int(0), standing.column_int(1), standing.column_int(2), standing.column_double(3), standing.column_double(4));
        }
        for (const auto& [id, zone] : book.get_zones()) {
            for (const user_data::zone_creature& one : zone.get_creatures()) {
                CHECK(places.contains({id, one.get_creature_id(), one.get_area(), one.get_spot().get_x(), one.get_spot().get_y()}));
            }
        }
    }

    // everything the card of a quest needs
    void cards_of_quests_are_read(const std::filesystem::path& file) {
        const user_data::reference_book book = user_data::reference_book::load(file);
        const user_data::quest_texts& texts = book.quest(10104).get_texts();
        CHECK(texts.get_monsters() == "Giadrome\nGiaprey" && texts.get_failure() == "Reward Zero\nTime Over" && texts.get_goal() == "Hunt the Giadrome" && texts.get_client() == "Pokke Village Chief");
        CHECK(book.card_picture("parchment").get_width() == 132 && book.card_picture("parchment").get_height() == 128);
        for (const std::string name : {"slaying", "gathering", "hunting", "hunting_other", "special", "treasure"}) {
            CHECK(book.card_picture(name).get_width() == 22);
        }
        for (const auto& [id, zone] : book.get_zones()) {
            CHECK(book.card_picture(zone.get_card_sign()).get_width() == 64);
        }
    }

    // every share of a zone is a source of its item and the other way round
    void sources_and_gathering_agree(const std::filesystem::path& file) {
        const user_data::reference_book book = user_data::reference_book::load(file);
        using user_data::guide_rank;
        using user_data::source_way;
        const std::map<user_data::gather_way, source_way> ways{{user_data::gather_way::gather, source_way::gather}, {user_data::gather_way::mine, source_way::mine}, {user_data::gather_way::bugs, source_way::bugs}};
        using key = std::tuple<int, source_way, int, guide_rank>;
        std::set<key> given;
        std::set<int> items;
        for (const auto& [id, zone] : book.get_zones()) {
            for (const guide_rank rank : {guide_rank::first, guide_rank::low, guide_rank::high, guide_rank::g, guide_rank::treasure, guide_rank::training}) {
                for (const user_data::gather_share& one : zone.shares_in(rank)) {
                    items.insert(one.get_item_id());
                    CHECK(one.get_least() > 0 && one.get_least() <= one.get_most() && one.get_most() <= 100);
                    if (rank != guide_rank::treasure && rank != guide_rank::training) {
                        given.emplace(one.get_item_id(), ways.at(one.get_way()), id, rank);
                    }
                }
            }
        }
        std::set<key> told;
        for (const int item : items) {
            for (const user_data::material_source& one : book.sources_of(item)) {
                if (one.get_way() == source_way::gather || one.get_way() == source_way::mine || one.get_way() == source_way::bugs) {
                    CHECK(told.emplace(item, one.get_way(), one.get_from().get_id(), *one.get_rank()).second);
                }
            }
        }
        CHECK(std::ranges::includes(given, told) && told.size() > 1000);
        for (const auto& [item, way, zone, rank] : given) {
            // the low rank stands for the first quests where they give the same
            CHECK(told.contains({item, way, zone, rank}) || (rank == guide_rank::first && told.contains({item, way, zone, guide_rank::low})));
        }
    }

    void vendors_are_read(const std::filesystem::path& file) {
        const user_data::loaded_game game = user_data::loaded_game::load(file);
        const user_data::reference_book book = user_data::reference_book::load(file);
        const user_data::vendor_book& vendors = book.get_vendors();
        using user_data::farm_place;
        using user_data::vendor;
        const auto after = [&](const vendor seller, const std::string& name) {
            const std::vector<user_data::shop_row>& sold = vendors.sold_by(seller);
            const auto found = std::ranges::find(sold, *game.find_item(name), &user_data::shop_row::get_item_id);
            return found->get_after() ? found->get_after()->get_quests() : std::vector<int>();
        };
        CHECK(vendors.sold_by(vendor::village_shop).size() == 83 && vendors.sold_by(vendor::guild_shop).size() == 79 && vendors.sold_by(vendor::points).size() == 12);
        CHECK(vendors.sold_by(vendor::farm).empty() && vendors.sold_by(vendor::traveller).empty());
        // one of four offers after every quest, one of five with the downloaded extras
        const auto offered = [&](const std::string& name) { return *std::ranges::find(vendors.get_offers(), *game.find_item(name), &user_data::offer_row::get_item_id); };
        CHECK(vendors.get_offers().size() == 76 && offered("Farcaster").chance(false) == 100 && offered("Farcaster").chance(true) == 100);
        CHECK(offered("Shock Trap").chance(false) == 0 && offered("Shock Trap").chance(true) == 20);
        const user_data::offer_row::prices_by_offer farcaster = offered("Farcaster").get_prices();
        CHECK(farcaster[0] == farcaster[1] && farcaster[1] == farcaster[2] && farcaster[3] == farcaster[4] && *farcaster[3] == *farcaster[2] / 2);
        CHECK(after(vendor::points, "Armor Sphere") == std::vector<int>{10104} && after(vendor::points, "Suiko Jewel").empty());
        CHECK(vendors.trenya_costs() == (std::vector<int>{200, 300, 500, 1000, 1500}) && vendors.get_trenya_places().size() == 7 && vendors.brought_from(0, 250).empty());
        for (int place = 0; place < 7; place++) {
            for (const int cost : vendors.trenya_costs()) {
                double sum = 0;
                for (const user_data::trenya_row& row : vendors.brought_from(place, cost)) {
                    sum += row.get_chance();
                }
                CHECK(std::abs(sum - 100) < 1e-6);
                // the amounts of an item together, the likeliest item first
                const std::vector<user_data::trenya_item> items = vendors.items_from(place, cost);
                std::set<int> once;
                std::size_t told = 0;
                double all = 0;
                for (const user_data::trenya_item& one : items) {
                    once.insert(one.get_item_id());
                    told += one.get_rows().size();
                    all += one.get_chance();
                    CHECK(std::ranges::all_of(one.get_rows(), [&](const user_data::trenya_row& row) { return row.get_item_id() == one.get_item_id(); }));
                }
                CHECK(once.size() == items.size() && told == vendors.brought_from(place, cost).size() && std::abs(all - sum) < 1e-6);
                CHECK(std::ranges::is_sorted(items, std::ranges::greater(), &user_data::trenya_item::get_chance));
            }
        }
        // one choice for all of the farm, a place without a list of a stage keeps the one before
        const auto& stages = vendors.get_farm_stages();
        CHECK(stages.size() == 6 && !stages.at(0) && stages.at(1)->is_any() && stages.at(1)->get_quests() == (std::vector<int>{10509, 1218}) && stages.at(5)->get_quests() == std::vector<int>{3233});
        CHECK(&vendors.farm_gives(farm_place::bugs, 4) == &vendors.farm_gives(farm_place::bugs, 5) && &vendors.farm_gives(farm_place::mine, 4) != &vendors.farm_gives(farm_place::mine, 5));
        CHECK(vendors.farm_gives(farm_place::mine, 0).size() == 19 && vendors.farm_gives(farm_place::mine, 5).size() == 34 && vendors.farm_gives(farm_place::net, 5).size() == 19);
        CHECK(vendors.get_veggie_trades().size() == 12 && vendors.get_veggie_spots().size() == 12 && vendors.get_veggie_spots().at(2).size() == 2 && vendors.get_veggie_spots().at(2).front().get_area() == 7 && vendors.get_veggie_gifts().size() == 17 && vendors.get_skills().size() == 49 && vendors.get_gifts().size() == 55);
        const auto dark = [&](const int row) { return vendors.farm_gives(farm_place::cave, 0).at(static_cast<std::size_t>(row)); };
        CHECK(vendors.farm_opened_by(farm_place::cave)->get_quests() == std::vector<int>{10401} && !vendors.farm_opened_by(farm_place::mine) && &vendors.farm_gives(farm_place::cave, 0) == &vendors.farm_gives(farm_place::cave, 5));
        CHECK(dark(0).get_item_id() == *game.find_item("Dark Piece") && dark(0).get_least() == 60 && dark(1).get_most() == 40);
        const user_data::gift_row& thanks = *std::ranges::find(vendors.get_gifts(), *game.find_item("Elder Thank You"), &user_data::gift_row::get_item_id);
        CHECK(thanks.get_giver() == user_data::villager::chief && thanks.get_after() && !thanks.get_reason());
        const user_data::gift_row& harp = *std::ranges::find(vendors.get_gifts(), *game.find_item("Wyverian Harp"), &user_data::gift_row::get_item_id);
        CHECK(harp.get_giver() == user_data::villager::trenya && harp.get_reason() == user_data::gift_reason(user_data::gift_deed::points_spent, 10000) && !harp.get_after());
        const std::vector<user_data::kitchen_table>& kitchen = vendors.get_kitchen();
        CHECK(kitchen.size() == 5 && kitchen.front().get_price() == 0 && kitchen.back().get_price() == 400);
        for (const user_data::kitchen_table& one : kitchen) {
            CHECK(one.get_ingredients().size() == 16 && one.get_meals().size() <= 28);
        }
        using user_data::food_kind;
        using user_data::meal_effect;
        CHECK(std::ranges::any_of(kitchen.back().get_meals(), [](const user_data::meal_row& meal) {
            return meal.get_first() == food_kind::fruit && meal.get_second() == food_kind::milk && meal.get_effects() == (std::vector<std::pair<meal_effect, int>>{{meal_effect::health, 50}, {meal_effect::dragon, 5}});
        }));
    }

    // everything somebody gives is a source of the item and the other way round
    void sources_and_vendors_agree(const std::filesystem::path& file) {
        const user_data::reference_book book = user_data::reference_book::load(file);
        const user_data::vendor_book& vendors = book.get_vendors();
        using user_data::source_way;
        using user_data::vendor;
        using key = std::tuple<int, source_way, reference_subject, int, int>; // the last two are the amount and the detail
        std::set<key> given;
        const auto by = [](const vendor seller) { return reference_subject(reference_kind::vendor, static_cast<int>(seller)); };
        for (const vendor seller : user_data::VENDORS) {
            const auto& sold = vendors.sold_by(seller);
            for (std::size_t row = 0; row < sold.size(); row++) {
                given.emplace(sold[row].get_item_id(), seller == vendor::points ? source_way::points : source_way::shop, by(seller), 0, static_cast<int>(row));
            }
        }
        for (std::size_t row = 0; row < vendors.get_offers().size(); row++) {
            given.emplace(vendors.get_offers()[row].get_item_id(), source_way::offer, by(vendor::traveller), 0, static_cast<int>(row));
        }
        for (int place = 0; place < 7; place++) {
            for (const int cost : vendors.trenya_costs()) {
                for (const user_data::trenya_row& row : vendors.brought_from(place, cost)) {
                    given.emplace(row.get_item_id(), source_way::trenya, by(vendor::trenya), row.get_amount(), place);
                }
            }
        }
        for (const user_data::farm_place place : user_data::FARM_PLACES) {
            for (const user_data::farm_row& row : vendors.farm_gives(place, 5)) {
                given.emplace(row.get_item_id(), source_way::farm, by(vendor::farm), row.get_amount(), static_cast<int>(place));
            }
        }
        for (std::size_t row = 0; row < vendors.get_gifts().size(); row++) {
            given.emplace(vendors.get_gifts()[row].get_item_id(), source_way::gift, by(vendor::gifts), vendors.get_gifts()[row].get_amount(), static_cast<int>(row));
        }
        for (const auto& [zone, trades] : vendors.get_veggie_trades()) {
            for (const user_data::veggie_trade& trade : trades) {
                given.emplace(trade.get_first_id(), source_way::veggie_trade, reference_subject(reference_kind::zone, zone), 1, 0);
                given.emplace(trade.get_second_id(), source_way::veggie_trade, reference_subject(reference_kind::zone, zone), 1, 0);
            }
            for (const user_data::chance_row& gift : vendors.get_veggie_gifts()) {
                given.emplace(gift.get_item_id(), source_way::veggie_gift, reference_subject(reference_kind::zone, zone), 1, 0);
            }
        }
        std::set<key> told;
        std::size_t count = 0;
        const common::sqlite_database database = common::sqlite_database::open_read_only(file);
        common::sqlite_statement items = database.prepare("SELECT ID FROM ITEM");
        while (items.step()) {
            for (const user_data::material_source& one : book.sources_of(items.column_int(0))) {
                if (one.get_way() >= source_way::shop) {
                    CHECK(!one.get_rank());
                    count++;
                    told.emplace(items.column_int(0), one.get_way(), one.get_from(), one.get_amount(), one.get_detail());
                }
            }
        }
        CHECK(told == given);
        CHECK(count == told.size());
    }

    // the sections in their order, each without a quest of another giver
    void village_and_guild_quests_stay_apart_in_the_catalog(const std::filesystem::path& file) {
        const user_data::loaded_game game = user_data::loaded_game::load(file);
        const user_data::reference_book book = user_data::reference_book::load(file);
        const user_data::reference_catalog catalog(game, book);
        using user_data::quest_section;
        const auto sections_of = [&](const user_data::rank_filter filter) {
            std::vector<quest_section> out;
            for (const user_data::reference_entry* entry : catalog.entries_by(reference_kind::quest, user_data::reference_order::game, filter)) {
                const user_data::quest_sign& sign = book.quest(entry->get_subject().get_id()).get_sign();
                CHECK((sign.get_section() == quest_section::village) == (sign.get_giver() == user_data::quest_giver::village));
                if (out.empty() || out.back() != sign.get_section()) {
                    out.push_back(sign.get_section());
                }
            }
            return out;
        };
        using enum quest_section;
        CHECK(sections_of(user_data::rank_filter::all) == (std::vector<quest_section>{village, nekoht, guild_low, guild_high, guild_g, event, challenge, treasure, training}));
        CHECK(sections_of(user_data::rank_filter::high) == (std::vector<quest_section>{village, nekoht, guild_high, event}));
        CHECK(sections_of(user_data::rank_filter::training) == (std::vector<quest_section>{challenge, training}));
        const auto quests_found = [&](const user_data::rank_filter filter) {
            const std::vector<user_data::reference_hits> hits = catalog.find("rathalos", filter);
            const auto found = std::ranges::find(hits, reference_kind::quest, &user_data::reference_hits::get_kind);
            return found != hits.end() ? found->get_entries().size() : 0;
        };
        CHECK(quests_found(user_data::rank_filter::g) < quests_found(user_data::rank_filter::all));
    }

    // a large monster of a quest has the way it goes through the zone, except where there is only one area
    void quests_know_the_ways_of_their_monsters(const std::filesystem::path& file) {
        const user_data::reference_book book = user_data::reference_book::load(file);
        int routes = 0;
        for (const auto& [id, quest] : book.get_quests()) {
            const user_data::zone_page& zone = book.zone(quest.get_zone_id());
            for (const user_data::quest_creature& one : quest.get_creatures()) {
                CHECK(book.creature(one.get_creature_id()).is_large() || one.get_routes().empty());
                for (const int number : one.get_routes() | std::views::transform(&user_data::quest_route::get_id)) {
                    CHECK(book.route(number) != nullptr);
                    const user_data::creature_route& route = *book.route(number);
                    routes++;
                    CHECK(!route.get_round().empty() && !route.get_stays().empty());
                    const std::vector<int>& round = route.get_round();
                    CHECK(std::ranges::all_of(round, [&](const int area) { return std::ranges::contains(route.get_stays(), area, &user_data::route_stay::get_area); }));
                    CHECK(route.is_round() || round.size() <= route.get_ways().size() + 1);
                    CHECK(std::ranges::is_sorted(route.get_stays(), std::ranges::greater{}, &user_data::route_stay::get_share));
                    CHECK(std::ranges::is_sorted(route.get_ways(), std::ranges::greater{}, &user_data::route_way::get_chance));
                    std::map<int, double> left;
                    for (const user_data::route_way& way : route.get_ways()) {
                        left[way.get_from()] += way.get_chance();
                        // also an area it only comes into now and then has a place on the map
                        CHECK(std::ranges::contains(route.get_stays(), way.get_from(), &user_data::route_stay::get_area) && std::ranges::contains(route.get_stays(), way.get_to(), &user_data::route_stay::get_area));
                    }
                    CHECK(std::ranges::all_of(left | std::views::values, [](const double all_ways) { return std::abs(all_ways - 1) < 1e-6; }));
                    CHECK(!zone.get_picture().get_pixels().empty());
                    const std::vector<user_data::route_stop>& chain = route.get_chain();
                    CHECK(!chain.empty() && chain.size() < 30);
                    std::set<std::pair<int, int>> turned;
                    for (const user_data::route_stop& stop : chain) {
                        double chance = 0;
                        for (const user_data::route_turn& turn : stop.get_turns()) {
                            turned.emplace(stop.get_area(), chain.at(turn.get_to()).get_area());
                            chance += turn.get_chance();
                        }
                        CHECK(stop.get_turns().empty() ? !route.is_round() : std::abs(chance - 1) < 1e-6);
                    }
                    CHECK(turned == (route.get_ways() | std::views::transform([](const user_data::route_way& way) { return std::pair(way.get_from(), way.get_to()); }) | std::ranges::to<std::set>()));
                }
            }
        }
        CHECK(routes > 500);
    }

    // the ways come with the fights of a monster, the book reads them while it is open
    void routes_come_with_the_fights(const std::filesystem::path& database) {
        const std::filesystem::path file = fresh_directory("later-routes") / "game.sqlite3";
        test_support::copy_without_fights(database, file);
        constexpr int khezu = 15;
        constexpr int rajang = 53;
        constexpr int other_rajang = 89;
        constexpr int snowy_mountains = 11;
        constexpr auto all = user_data::rank_filter::all;
        user_data::reference_book book = user_data::reference_book::load(file);
        const user_data::reference_book whole = user_data::reference_book::load(database);
        // one for all that is not known yet, where it starts is
        const auto missing = book.routes_of(khezu, snowy_mountains, all);
        CHECK(missing.size() == 1 && missing.front().get_route() == nullptr && !missing.front().get_areas().empty());
        // the program of the monster tells it without a fight
        CHECK(missing.front().get_sleep().get_nest().has_value());
        CHECK(std::ranges::all_of(whole.routes_of(khezu, snowy_mountains, all), &user_data::zone_route::get_route));
        CHECK(book.read_new_routes(file).empty());
        test_support::finish_fights_of("Khezu", database, file);
        CHECK(book.read_new_routes(file) == std::set{khezu});
        const auto routes = book.routes_of(khezu, snowy_mountains, all);
        const auto expected = whole.routes_of(khezu, snowy_mountains, all);
        CHECK(!routes.empty() && std::ranges::equal(routes, expected, [](const user_data::zone_route& one, const user_data::zone_route& other) { return one.get_route()->looks_like(*other.get_route()) && one.get_areas() == other.get_areas(); }));
        // what was read before stays where it is
        test_support::finish_fights_of("Rajang", database, file);
        CHECK(book.read_new_routes(file) == (std::set{rajang, other_rajang}));
        CHECK(std::ranges::equal(book.routes_of(khezu, snowy_mountains, all), routes, {}, &user_data::zone_route::get_route, &user_data::zone_route::get_route));
        constexpr int velociprey = 16;
        CHECK(book.routes_of(velociprey, snowy_mountains, all).empty());
    }

    void routes_of_a_zone_are_told_once(const std::filesystem::path& file) {
        const user_data::reference_book book = user_data::reference_book::load(file);
        constexpr int khezu = 15;
        constexpr int snowy_mountains = 11;
        const std::vector<user_data::zone_route> routes = book.routes_of(khezu, snowy_mountains, user_data::rank_filter::all);
        CHECK(!routes.empty() && routes.front().get_sleep().get_nest().has_value() && book.zone(snowy_mountains).label_of(routes.front().get_sleep().get_nest()->get_area()) == 3);
        CHECK(book.routes_of(khezu, snowy_mountains, user_data::rank_filter::g).size() <= routes.size());
        constexpr int velociprey = 16;
        CHECK(book.routes_of(velociprey, snowy_mountains, user_data::rank_filter::all).empty());
        for (const int zone : book.get_zones() | std::views::keys) {
            for (const int creature : book.get_creatures() | std::views::keys) {
                const std::vector<user_data::zone_route> all = book.routes_of(creature, zone, user_data::rank_filter::all);
                for (std::size_t first = 0; first < all.size(); first++) {
                    for (std::size_t second = first + 1; second < all.size(); second++) {
                        CHECK(!all[first].get_route()->looks_like(*all[second].get_route()));
                    }
                }
            }
        }
    }

    // Azure Rathalos begins in area 5 or in area 4 of the same zone, each has its own way
    void routes_tell_where_they_start(const std::filesystem::path& file) {
        const user_data::reference_book book = user_data::reference_book::load(file);
        constexpr int azure_rathalos = 49;
        constexpr int forest_by_day = 2;
        const user_data::zone_page& zone = book.zone(forest_by_day);
        std::map<int, std::set<user_data::guide_rank>> told;
        for (const user_data::zone_route& one : book.routes_of(azure_rathalos, forest_by_day, user_data::rank_filter::all)) {
            CHECK(one.get_areas().size() == 1);
            told[zone.label_of(*one.get_areas().begin()).value()] = one.get_ranks();
        }
        CHECK(told == (std::map<int, std::set<user_data::guide_rank>>{{4, {user_data::guide_rank::high}}, {5, {user_data::guide_rank::low, user_data::guide_rank::high, user_data::guide_rank::g}}}));
        // the ways of a zone have every place of the monster
        for (const int id : book.get_zones() | std::views::keys) {
            for (const auto& [creature, page] : book.get_creatures()) {
                const std::vector<user_data::zone_route> routes = book.routes_of(creature, id, user_data::rank_filter::all);
                if (routes.empty()) {
                    continue;
                }
                std::set<std::pair<int, user_data::guide_rank>> places;
                for (const user_data::zone_route& one : routes) {
                    for (const int area : one.get_areas()) {
                        for (const user_data::guide_rank rank : one.get_ranks()) {
                            places.emplace(area, rank);
                        }
                    }
                }
                CHECK(std::ranges::all_of(book.zone(id).get_creatures(), [&](const user_data::zone_creature& one) { return one.get_creature_id() != creature || places.contains({one.get_area(), user_data::usual_rank(one.get_rank())}); }));
            }
        }
    }

    void catalog_has_everything(const std::filesystem::path& file) {
        const user_data::loaded_game game = user_data::loaded_game::load(file);
        const user_data::reference_catalog catalog(game, user_data::reference_book::load(file));
        CHECK(catalog.entries(reference_kind::material).size() == 1090);
        CHECK(catalog.entries(reference_kind::decoration).size() == 168);
        CHECK(catalog.entries(reference_kind::armor).size() == 2075);
        CHECK(catalog.entries(reference_kind::weapon).size() == 1502);
        CHECK(catalog.entries(reference_kind::quest).size() == 502);
        CHECK(catalog.entries(reference_kind::large_monster).size() == 60 && catalog.entries(reference_kind::small_monster).size() == 23 && catalog.entries(reference_kind::zone).size() == 29 && catalog.entries(reference_kind::vendor).size() == 9);
        CHECK(catalog.entries(reference_kind::vendor).front().get_name() == "Village Shop" && catalog.entries(reference_kind::vendor).back().get_name() == "Villagers' Gifts");
        const std::set<std::string> materials = names_of(catalog.entries(reference_kind::material));
        CHECK(materials.contains("Potion") && materials.contains("Iron Ore"));
        CHECK(!materials.contains("Dummy") && !materials.contains("No Coating") && !materials.contains("Guts Jewel"));
        for (const reference_kind kind : user_data::REFERENCE_KINDS) {
            CHECK(std::ranges::all_of(catalog.entries(kind), [&](const user_data::reference_entry& entry) {
                return entry.get_subject().get_kind() == kind && catalog.knows(entry.get_subject());
            }));
        }
        CHECK(!catalog.knows({reference_kind::material, *game.find_item("Dummy")}) && !catalog.knows({reference_kind::weapon, -1}));
    }

    void catalog_keeps_the_order_of_the_game(const std::filesystem::path& file) {
        const user_data::loaded_game game = user_data::loaded_game::load(file);
        const user_data::reference_catalog catalog(game, user_data::reference_book::load(file));
        const auto ordered = [&catalog](const reference_kind kind, const auto& number_of) {
            return std::ranges::is_sorted(catalog.entries(kind), {}, [&](const user_data::reference_entry& entry) { return number_of(entry); });
        };
        CHECK(ordered(reference_kind::material, [](const user_data::reference_entry& entry) { return entry.get_subject().get_id(); }));
        CHECK(ordered(reference_kind::decoration, [&](const user_data::reference_entry& entry) { return *game.find_item(entry.get_name()); }));
        const common::sqlite_database database = common::sqlite_database::open_read_only(file);
        // the group of the gear and its place in the box within the group
        const auto places = [&database](const std::string& sql) {
            std::map<int, std::pair<int, int>> out;
            common::sqlite_statement query = database.prepare(sql);
            while (query.step()) {
                out.emplace(query.column_int(0), std::pair(query.column_int(1), query.column_int(2)));
            }
            return out;
        };
        const std::map<int, std::pair<int, int>> pieces = places("SELECT ARMOR_PIECE_ID, TYPE, BOX_ORDER FROM ARMOR_GAME_INDEXES ORDER BY GAME_INDEX");
        CHECK(ordered(reference_kind::armor, [&](const user_data::reference_entry& entry) { return pieces.at(entry.get_subject().get_id()); }));
        const std::map<int, std::pair<int, int>> weapons = places("SELECT ID, CLASS, BOX_ORDER FROM WEAPON");
        using enum data_structures::weapon_class;
        const std::vector<data_structures::weapon_class> classes = {great_sword, long_sword, hammer, hunting_horn, lance, gunlance, sword_and_shield, dual_blades, light_bowgun, heavy_bowgun, bow};
        CHECK(ordered(reference_kind::weapon, [&](const user_data::reference_entry& entry) {
            const auto [kind, order] = weapons.at(entry.get_subject().get_id());
            return std::pair(std::ranges::find(classes, static_cast<data_structures::weapon_class>(kind)) - classes.begin(), order);
        }));
    }

    void catalog_orders_by_name_too(const std::filesystem::path& file) {
        const user_data::loaded_game game = user_data::loaded_game::load(file);
        const user_data::reference_catalog catalog(game, user_data::reference_book::load(file));
        for (const reference_kind kind : user_data::REFERENCE_KINDS) {
            const std::vector<const user_data::reference_entry*> named = catalog.entries_by(kind, user_data::reference_order::name);
            CHECK(named.size() == catalog.entries(kind).size());
            CHECK(std::ranges::is_sorted(named, {}, [](const user_data::reference_entry* entry) { return util::string_tools::fold_case(entry->get_name()); }));
            const std::vector<const user_data::reference_entry*> in_game = catalog.entries_by(kind, user_data::reference_order::game);
            CHECK(std::ranges::equal(in_game, catalog.entries(kind), {}, [](const user_data::reference_entry* entry) { return entry; }, [](const user_data::reference_entry& entry) { return &entry; }));
        }
    }

    void catalog_opens_a_jewel_as_decoration(const std::filesystem::path& file) {
        const user_data::loaded_game game = user_data::loaded_game::load(file);
        const user_data::reference_catalog catalog(game, user_data::reference_book::load(file));
        const auto jewel = std::ranges::find(game.get_data().get_decorations(), std::string("Guts Jewel"), &data_structures::decoration::get_name);
        CHECK(catalog.of_item(*game.find_item("Guts Jewel")) == reference_subject(reference_kind::decoration, jewel->get_id()));
        const int ore = *game.find_item("Iron Ore");
        CHECK(catalog.of_item(ore) == reference_subject(reference_kind::material, ore));
        CHECK(catalog.item_of({reference_kind::decoration, jewel->get_id()}) == game.find_item("Guts Jewel") && catalog.item_of({reference_kind::material, ore}) == ore);
        CHECK(!catalog.item_of({reference_kind::armor, 1}).has_value() && !catalog.item_of({reference_kind::decoration, -1}).has_value());
        CHECK(!catalog.of_item(*game.find_item("Dummy")).has_value() && !catalog.of_item(-1).has_value());
        const int blade = game.get_weapons().find("Buster Blade")->get_id();
        CHECK(catalog.of_gear({user_data::gear_kind::weapon, blade}) == reference_subject(reference_kind::weapon, blade));
        const int helm = piece_id_of(game, "Rathalos Helm");
        CHECK(catalog.of_gear({user_data::gear_kind::piece, helm}) == reference_subject(reference_kind::armor, helm));
        CHECK(catalog.of_gear({user_data::gear_kind::decoration, jewel->get_id()}) == reference_subject(reference_kind::decoration, jewel->get_id()));
        CHECK(!catalog.of_gear({user_data::gear_kind::piece, -1}).has_value());
    }

    void catalog_finds_in_every_kind(const std::filesystem::path& file) {
        const user_data::loaded_game game = user_data::loaded_game::load(file);
        const user_data::reference_catalog catalog(game, user_data::reference_book::load(file));
        const std::vector<user_data::reference_hits> plate = catalog.find("  RATHALOS PLATE ");
        CHECK(plate.size() == 1 && plate.at(0).get_kind() == reference_kind::material && names_of(plate.at(0).get_entries()) == std::set<std::string>{"Rathalos Plate"});
        const std::vector<user_data::reference_hits> guts = catalog.find("guts jewel");
        CHECK(guts.size() == 1 && guts.at(0).get_kind() == reference_kind::decoration);
        CHECK(guts.size() == 1 && names_of(guts.at(0).get_entries()) == std::set<std::string>({"Guts Jewel", "More Guts Jewel"}));
        // in the order of the tabs
        const std::vector<user_data::reference_hits> rathalos = catalog.find("rathalos");
        CHECK(rathalos.size() >= 2 && rathalos.front().get_kind() == reference_kind::material && std::ranges::is_sorted(rathalos, {}, &user_data::reference_hits::get_kind));
        CHECK(catalog.find("xyzzy").empty());
        // nothing is a wildcard
        CHECK(catalog.find("%").empty() && catalog.find("_").empty());
        const std::vector<user_data::reference_hits> quoted = catalog.find("cat's soul");
        CHECK(quoted.size() == 1 && names_of(quoted.at(0).get_entries()) == std::set<std::string>({"Cat's Soul", "Cat's Soul G"}));
        for (const std::string blank : {"", "   "}) {
            const std::vector<user_data::reference_hits> all = catalog.find(blank);
            CHECK(all.size() == user_data::REFERENCE_KINDS.size());
            CHECK(std::ranges::all_of(all, [&](const user_data::reference_hits& hits) { return hits.get_entries().size() == catalog.entries(hits.get_kind()).size(); }));
        }
    }

    // against the tables themselves: every row of a recipe and nothing else, each once
    void catalog_tells_what_a_material_is_for(const std::filesystem::path& file) {
        using data_structures::step_kind;
        using user_data::gear_kind;
        const user_data::loaded_game game = user_data::loaded_game::load(file);
        const user_data::reference_catalog catalog(game, user_data::reference_book::load(file));
        using use = std::tuple<int, gear_kind, int, step_kind, int>;
        std::set<use> stored;
        const common::sqlite_database database = common::sqlite_database::open_read_only(file);
        const auto read = [&](const gear_kind kind, const std::string& query) {
            common::sqlite_statement rows = database.prepare(query);
            while (rows.step()) {
                const std::string way = rows.column_text(2);
                stored.emplace(rows.column_int(0), kind, rows.column_int(1), way == "upgrade" ? step_kind::upgrade : way == "ticket" ? step_kind::ticket : step_kind::forge,
                               rows.column_int(3));
            }
        };
        read(gear_kind::piece, "SELECT ITEM_ID, ARMOR_PIECE_ID, CASE UPGRADE WHEN 0 THEN 'forge' ELSE 'ticket' END, AMOUNT FROM ARMOR_PIECE_MATERIALS");
        read(gear_kind::weapon, "SELECT ITEM_ID, WEAPON_ID, KIND, AMOUNT FROM WEAPON_MATERIALS");
        read(gear_kind::decoration, "SELECT ITEM_ID, DECORATION_ID, 'forge', AMOUNT FROM DECORATION_MATERIALS");
        CHECK(stored.size() > 10000);
        std::set<use> told;
        std::size_t rows = 0;
        common::sqlite_statement items = database.prepare("SELECT ID FROM ITEM");
        while (items.step()) {
            const int item = items.column_int(0);
            for (const user_data::material_use& one : catalog.uses_of(item)) {
                told.emplace(item, one.get_gear().get_kind(), one.get_gear().get_id(), one.get_way(), one.get_amount());
                rows++;
            }
            CHECK(std::ranges::is_sorted(catalog.uses_of(item), {}, [](const user_data::material_use& one) {
                constexpr std::array ORDER = {gear_kind::weapon, gear_kind::piece, gear_kind::decoration};
                return std::ranges::find(ORDER, one.get_gear().get_kind()) - ORDER.begin();
            }));
        }
        CHECK(told == stored);
        CHECK(rows == told.size());

        const std::vector<user_data::material_use>& horn = catalog.uses_of(*game.find_item("HrdFatlisCrmHorn"));
        const auto count = [&horn](const gear_kind kind, const step_kind way) {
            return std::ranges::count_if(horn, [&](const user_data::material_use& one) { return one.get_gear().get_kind() == kind && one.get_way() == way; });
        };
        CHECK(horn.size() == 10 && count(gear_kind::piece, step_kind::forge) == 6 && count(gear_kind::weapon, step_kind::forge) == 1 && count(gear_kind::weapon, step_kind::upgrade) == 3);
        CHECK(catalog.uses_of(*game.find_item("Armor Sphere")).empty() && catalog.uses_of(-1).empty());
        // by name within a kind
        std::vector<std::string> pieces;
        for (const user_data::material_use& one : horn) {
            if (one.get_gear().get_kind() == gear_kind::piece) {
                const auto& records = game.get_data().get_armor_pieces();
                pieces.push_back(std::ranges::find(records, one.get_gear().get_id(), [](const data_structures::armor_piece_record& record) { return record.get_piece()->get_id(); })->get_piece()->get_name());
            }
        }
        CHECK(std::ranges::is_sorted(pieces));
    }

    void catalog_tells_upgrades(const std::filesystem::path& file) {
        const user_data::loaded_game game = user_data::loaded_game::load(file);
        const user_data::reference_catalog catalog(game, user_data::reference_book::load(file));
        const auto id_of = [&game](const std::string& name) { return game.get_weapons().find(name)->get_id(); };
        CHECK(catalog.upgrades_of(id_of("Buster Blade")) == std::vector<int>({id_of("Cat's Soul"), id_of("Ravager Blade")}));
        CHECK(catalog.upgrades_of(-1).empty());
        std::set<std::pair<int, int>> stored;
        const common::sqlite_database database = common::sqlite_database::open_read_only(file);
        common::sqlite_statement rows = database.prepare("SELECT FROM_ID, TO_ID FROM WEAPON_UPGRADE");
        while (rows.step()) {
            stored.emplace(rows.column_int(0), rows.column_int(1));
        }
        std::set<std::pair<int, int>> told;
        for (const data_structures::weapon& weapon : game.get_weapons().get_weapons()) {
            for (const int next : catalog.upgrades_of(weapon.get_id())) {
                told.emplace(weapon.get_id(), next);
            }
        }
        CHECK(stored.size() > 500 && told == stored);
    }
}

// the checks against the game data and the ISO, the ctest entry mhfu_app_game_tests
int game_part() {
    const char* database = std::getenv(common::database_location::variable().c_str());
    const char* iso_path = std::getenv("SETSMITH_ISO");
    if (database == nullptr || *database == '\0' || !std::filesystem::is_regular_file(database) || iso_path == nullptr || *iso_path == '\0' ||
        !std::filesystem::is_regular_file(iso_path)) {
        std::cout << "SKIPPED: the checks against the game data need SETSMITH_ISO and the game data ctest builds from it\n";
        return SKIPPED;
    }
    {
        RUN_CHOSEN(test_reference_search_round_trip, database);
        RUN_CHOSEN(branches_are_named_by_their_thresholds, database);
        RUN_CHOSEN(test_inspect_real_game_data, database);
        RUN_CHOSEN(run_search_matches_the_command_line, database);
        RUN_CHOSEN(nothing_to_search_is_complete, database);
        RUN_CHOSEN(choices_cover_the_game, database);
        RUN_CHOSEN(skill_groups_cover_the_game, database);
        RUN_CHOSEN(set_cost_of_the_sketch, database);
        RUN_CHOSEN(key_items_of_the_sketch, database);
        RUN_CHOSEN(obtained_items_need_a_progress, database);
        RUN_CHOSEN(goal_of_the_sketch_round_trip, database);
        RUN_CHOSEN(resolve_goal_reports_a_missing_weapon, database);
        RUN_CHOSEN(bowgun_refit_on_real_data, database);
        RUN_CHOSEN(knockout_tree_on_real_data, database);
        RUN_CHOSEN(every_weapon_tree_lays_out, database);
        RUN_CHOSEN(every_weapon_family_lays_out, database);
        RUN_CHOSEN(every_reference_set_is_placed, database);
        RUN_CHOSEN(default_excluded_pieces_are_the_training_piercings, database);
        RUN_CHOSEN(placement_leaves_the_searchers_free_slots, database);
        RUN_CHOSEN(placement_stays_far_below_its_step_bound, database);
        RUN_CHOSEN(test_extra_matches_the_command_line_for_the_reference, database);
        RUN_CHOSEN(test_extra_for_one_threshold, database);
        RUN_CHOSEN(test_extra_without_base_sets, database);
        RUN_CHOSEN(stop_during_a_candidate_is_not_counted, database);
        RUN_CHOSEN(exclusions_apply_to_the_candidates, database);
        RUN_CHOSEN(live_results_hear_many_branches, database);
        RUN_CHOSEN(extra_on_a_tree_reports_branches, database);
        RUN_CHOSEN(extra_offers_no_threshold_of_a_group, database);
        RUN_CHOSEN(extra_levels_start_above_the_search, database);
        RUN_CHOSEN(extra_leaves_out_lower_ones_of_a_group, database);
        RUN_CHOSEN(extra_on_a_tree_searches_only_branches, database);
        RUN_CHOSEN(game_data_has_icons, database);
        RUN_CHOSEN(game_data_has_every_table, database);
        RUN_CHOSEN(loaded_game_has_icons_and_colours, database);
        RUN_CHOSEN(loaded_game_has_save_data, database);
        RUN_CHOSEN(smithy_book_reads_both_ways, database);
        RUN_CHOSEN(smithy_book_tells_the_ways, database);
        RUN_CHOSEN(item_combinations_read_both_ways, database);
        RUN_CHOSEN(description_book_knows_everything, database);
        RUN_CHOSEN(weapon_stats_have_shelling_and_coatings, database);
        RUN_CHOSEN(ammo_clips_by_name, database);
        RUN_CHOSEN(felyne_stage_is_the_lowest, database);
        RUN_CHOSEN(game_data_has_the_box_order, database);
        RUN_CHOSEN(loaded_game_orders_gear_as_the_box, database);
        RUN_CHOSEN(loaded_game_has_game_order, database);
        RUN_CHOSEN(decorations_have_game_colours, database);
        RUN_CHOSEN(weapon_properties_from_the_game, database);
        RUN_CHOSEN(weapons_with_skills_on_real_data, database);
        RUN_CHOSEN(affinity_from_the_sharpness_of_every_weapon, database);
        RUN_CHOSEN(weapon_ways_on_real_data, database);
        RUN_CHOSEN(bowgun_goal_is_the_target_of_the_cost, database);
        RUN_CHOSEN(extra_without_groups_has_no_branches, database);
        RUN_CHOSEN(extra_tells_the_defence_without_extras, database);
        RUN_CHOSEN(extra_sets_match_the_rows, database);
        RUN_CHOSEN(extra_sets_offer_one_without_penalties, database);
        RUN_CHOSEN(extra_sets_count_no_wanted_negative, database);
        RUN_CHOSEN(extra_sets_stopped_are_empty, database);
        RUN_CHOSEN(combinations_match_every_pair, database);
        RUN_CHOSEN(owned_from_rejects_unknown_piece, database);
        RUN_CHOSEN(progress_comes_from_the_save, database);
        RUN_CHOSEN(owned_and_sold_gear_is_in_reach, database);
        RUN_CHOSEN(made_up_save_round_trips, database);
        RUN_CHOSEN(a_game_without_fights_loads, database);
        RUN_CHOSEN(a_finished_monster_is_simulated, database);
        RUN_CHOSEN(no_damage_without_fights, database);
        RUN_CHOSEN(vendors_are_read, database);
        RUN_CHOSEN(sources_and_vendors_agree, database);
        RUN_CHOSEN(quests_know_the_ways_of_their_monsters, database);
        RUN_CHOSEN(routes_come_with_the_fights, database);
        RUN_CHOSEN(routes_of_a_zone_are_told_once, database);
        RUN_CHOSEN(routes_tell_where_they_start, database);
        RUN_CHOSEN(catalog_has_everything, database);
        RUN_CHOSEN(sources_and_rewards_agree, database);
        RUN_CHOSEN(sources_and_carves_agree, database);
        RUN_CHOSEN(a_monster_page_tells_what_the_game_has, database);
        RUN_CHOSEN(health_is_a_range, database);
        RUN_CHOSEN(zones_are_read, database);
        RUN_CHOSEN(cards_of_quests_are_read, database);
        RUN_CHOSEN(sources_and_gathering_agree, database);
        RUN_CHOSEN(rathalos_plate_comes_from_four_quests, database);
        RUN_CHOSEN(village_and_guild_quests_stay_apart_in_the_catalog, database);
        RUN_CHOSEN(catalog_keeps_the_order_of_the_game, database);
        RUN_CHOSEN(catalog_orders_by_name_too, database);
        RUN_CHOSEN(catalog_opens_a_jewel_as_decoration, database);
        RUN_CHOSEN(catalog_finds_in_every_kind, database);
        RUN_CHOSEN(catalog_tells_what_a_material_is_for, database);
        RUN_CHOSEN(catalog_tells_upgrades, database);
    }

    RUN_CHOSEN(save_cipher_from_iso, iso_path);
    RUN_CHOSEN(unlock_reports_reasons, database);

    if (!chosen.is_complete()) {
        check(false, "every named test and at least one test of a part exists", __LINE__);
    }
    return finish();
}

int main(const int argc, char** argv) {
    if (argc > 1 && std::string_view(argv[1]) == "--game") {
        const std::optional<test_choice> choice = test_choice::from({argv + 2, argv + argc});
        if (!choice) {
            std::cerr << "--part is a number of all, as 2/4\n";
            return 2;
        }
        chosen = *choice;
        return game_part();
    }
    RUN(run_one_reports_an_exception_and_goes_on);
    RUN(run_counts_a_thrown_test_as_one_failure);
    RUN(test_choice_deals_every_test_once);
    RUN(fights_go_by_name);
    RUN(waiting_fights_follow_the_game_data);
    RUN(the_chosen_one_interrupts);
    RUN(a_clicked_one_waits_for_the_running);
    RUN(a_pause_stops_all);
    RUN(a_choice_in_a_pause_runs_alone);
    RUN(a_pause_ends_a_lone_one);
    RUN(the_remembered_one_waits_in_a_pause);
    RUN(the_same_choice_is_no_new_one);
    RUN(a_finished_choice_runs_nothing);
    RUN(a_failed_one_is_skipped);
    RUN(the_fights_are_counted);
    RUN(the_time_is_told_after_three);
    RUN(history_goes_back_and_forward);
    RUN(history_keeps_the_scroll);
    RUN(history_ignores_the_same_subject);
    RUN(history_keeps_what_was_looked_for);
    RUN(rank_filter_shows_the_first_quests_as_low);
    RUN(weakest_elements_of_a_tie);
    RUN(no_weakness_without_elements);
    RUN(aes128_fips197);
    RUN(aes128_cbc_chains);
    RUN(aes128_rejects_bad_lengths);
    RUN(sha1_fips180);
    RUN(unlock_tries_japan_second);
    RUN(read_file_refuses_a_huge_file);
    RUN(hunter_block_reads_entries);
    RUN(bowgun_state_from_field);
    RUN(routes_look_alike_wherever_they_begin);
    RUN(import_errors_have_reasons);
    RUN(problem_of_an_import_does_not_ask_again);
    RUN(problem_of_maps_codes);
    RUN(made_up_game_loads);
    RUN(made_up_game_has_one_set_per_skill);
    RUN(test_save_and_load_keep_everything);
    RUN(test_list_and_remove);
    RUN(test_summary_has_conditions_and_count);
    RUN(test_rename_search);
    RUN(test_user_file_versions);
    RUN(test_records_refuse_a_newer_file);
    RUN(test_saved_search_keeps_its_name);
    RUN(test_same_name_keeps_both);
    RUN(test_suggested_name_lists_the_thresholds);
    RUN(test_version_1_file_is_upgraded);
    RUN(test_version_1_name_follows_positions_after_analyze);
    RUN(test_current_search_round_trip);
    RUN(test_current_search_is_not_listed);
    RUN(only_reachable_is_saved);
    RUN(left_out_names_join_the_exclusions);
    RUN(test_version_2_file_upgrades_to_3);
    RUN(test_tree_round_trip);
    RUN(test_version_3_file_upgrades_to_4);
    RUN(version_4_file_upgrades_to_5);
    RUN(version_5_file_upgrades_to_6);
    RUN(version_6_file_upgrades_to_7);
    RUN(version_7_file_upgrades_to_8);
    RUN(file_of_version_8_has_no_progress);
    RUN(file_of_version_13_has_no_cleared_quests);
    RUN(file_of_version_9_has_no_monster);
    RUN(chosen_monster_is_kept);
    RUN(file_of_version_10_keeps_its_monster);
    RUN(file_of_version_11_keeps_its_monster);
    RUN(file_of_version_12_keeps_its_monster);
    RUN(ranks_of_weapons);
    RUN(progress_is_kept_with_the_owned_list);
    RUN(recipe_shows_by_the_rule_of_the_game);
    RUN(felyne_stage_follows_the_level);
    RUN(goal_round_trip_keeps_everything);
    RUN(goals_are_newest_first);
    RUN(goal_edits_write_one_row);
    RUN(remove_goal_removes_its_rows);
    RUN(same_set_tells_plate_apart);
    RUN(owned_round_trip);
    RUN(replace_owned_overwrites_edits);
    RUN(restore_owned_without_source_forgets_it);
    RUN(set_money_keeps_sex_and_source);
    RUN(owned_edits_are_written_at_once);
    RUN(live_results_keeps_only_the_best);
    RUN(live_results_reports_progress_and_stop);
    RUN(listeners_share_the_stop);
    RUN(material_names_come_from_recipes);
    RUN(overview_names_penalties_and_extras);
    RUN(weapon_paths_in_order);
    RUN(weapon_paths_start_at_owned);
    RUN(weapon_paths_are_told_apart_by_the_start);
    RUN(drawn_way_is_the_last_choice);
    RUN(cost_of_unknown_piece_is_a_gap);
    RUN(cost_of_unknown_decoration_is_a_gap);
    RUN(cost_of_unknown_weapon_is_a_gap);
    RUN(cost_of_bowgun_with_foreign_attachment_is_a_gap);
    RUN(cost_of_piece_below_level_zero_is_a_gap);
    RUN(cost_tables_know_their_ids);
    RUN(cheapest_way_is_chosen);
    RUN(owned_piece_costs_nothing_but_upgrades);
    RUN(owned_piece_above_the_top_needs_no_upgrade);
    RUN(decorations_count_box_and_attached);
    RUN(materials_add_up_with_have);
    RUN(upgrade_sums_every_piece);
    RUN(piece_without_way_is_unknown);
    RUN(decoration_without_price_is_unknown);
    RUN(named_choices_round_trip);
    RUN(choices_of_drops_what_is_missing);
    RUN(goal_name_from_skills);
    RUN(progress_counts_the_goal);
    RUN(player_choice_wins);
    RUN(choice_survives_owning);
    RUN(no_weapon_no_weapon_row);
    RUN(owned_weapon_wins_a_tie);
    RUN(bowgun_refit_counts_in_upgrade);
    RUN(owned_bowgun_upgrades_from_its_state);
    RUN(bowgun_target_is_the_players);
    RUN(bowgun_target_below_owned_falls_back);
    RUN(without_weapon_forgets_way_and_target);
    RUN(no_refit_for_other_weapons);
    RUN(layout_of_merging_chains);
    RUN(layout_of_uneven_chains);
    RUN(layout_of_a_lone_weapon);
    RUN(layout_around_a_weapon);
    RUN(swap_list_by_kind_and_slots);
    RUN(path_from_takes_the_first_chain);
    RUN(placement_fills_the_big_slots_first_when_needed);
    RUN(free_slots_by_size);
    RUN(weapon_values_keep_their_bounds);
    RUN(weapon_words_name_every_value);
    RUN(skills_change_only_their_weapons);
    RUN(session_starts_idle);
    RUN(import_blocks_the_start);
    RUN(complete_search_can_be_saved_once);
    RUN(stopped_or_failed_search_cannot_be_saved);
    RUN(failed_search_keeps_live_sets);
    RUN(extra_run_keeps_can_save);
    RUN(first_round_finishes_only_complete_with_base_sets);
    RUN(failed_round_still_records);
    RUN(round_for_all_waits);
    RUN(branches_told_once_per_run);
    RUN(opened_form_is_remembered);
    RUN(placement_gives_up_when_the_jewels_do_not_fit);
    RUN(placement_gives_up_on_free_slots_out_of_reach);
    RUN(plate_jewels_stay_in_the_plate);
    RUN(torso_inc_counts_each_jewel_once);
    RUN(test_names_survive_new_ids);
    RUN(test_saved_decorations_follow_the_names);
    RUN(test_missing_names_are_reported);
    RUN(conditions_keep_the_tree);
    RUN(resolve_reports_a_missing_leaf_of_a_group);
    RUN(test_inspect_states);
    RUN(threshold_choice_keeps_the_highest);
    RUN(threshold_choice_blocks_the_lower);
    RUN(enabled_part_drops_what_is_off);
    RUN(invalid_groups_skip_disabled_parts);
    RUN(condition_text_names_groups);
    RUN(highest_holds_within_one_group);
    RUN(edits_follow_the_path);
    RUN(edits_refuse_the_root);
    RUN(edits_refuse_a_missing_path);
    RUN(with_leaf_keeps_one_name);
    RUN(book_needs_a_finished_first_round);
    RUN(book_counts_the_levels);
    RUN(book_pairs_only_reachable_singles_of_other_skills);
    RUN(book_skips_what_is_known);
    RUN(book_tells_whether_a_round_is_left);
    RUN(book_for_all_uses_the_largest_and_no_twins);
    RUN(book_for_all_finishes_a_stopped_round);
    RUN(book_for_all_follows_a_row_round);
    RUN(skill_groups_keep_their_order);
    RUN(thresholds_fall_into_their_groups);

    return finish();
}
