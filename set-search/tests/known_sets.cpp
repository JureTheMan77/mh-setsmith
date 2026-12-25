//
// sets that are known to work in the game, checked against the database
//
// unlike tests/tests.cpp this test needs the database, because the point is to catch a wrong value
// in the data, not a wrong rule in the code. the sets and their numbers come from actual play, so
// they are the only check that does not lean on Data or on the guide.
//
// the SQLite file is named by SETSMITH_DB, and without the variable or the file the test says so and
// passes, so that a build on a machine without the game data does not fail.
//
// the test asks for the fewest weapon slots that make the jewels fit and does not name the weapon,
// because these notes do not say which one each set is worn with. it was this question that exposed
// the bow slots being read from the wrong byte, fixed in the loader on 2026-08-04.
//

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <functional>
#include <iostream>
#include <limits>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <random>
#include <stdexcept>
#include <string>
#include <tuple>
#include <vector>

#include "data_structures/armor_costs.h"
#include "data_structures/armor_piece.h"
#include "data_structures/armor_set.h"
#include "data_structures/bowgun_refit.h"
#include "data_structures/decoration_costs.h"
#include "data_structures/weapon_tree.h"
#include "common/database_location.h"
#include "common/schema_version.h"
#include "common/sqlite_database.h"
#include "common/string_tools.h"
#include "data_structures/game_data.h"
#include "data_structures/exclusions.h"
#include "data_structures/recipe_book.h"
#include "data_structures/skill_names.h"
#include "db/controller.h"
#include "search_logic/condition_branches.h"
#include "search_logic/exclusion_filter.h"
#include "search_logic/result_text.h"
#include "search_logic/search.h"
#include "search_logic/search_rules.h"
#include "search_logic/threshold_group.h"
#include "in_parallel.h"
#include "printed_search.h"

namespace {
    using search_logic::hunter_class;
    using search_logic::hunter_sex;
    using search_logic::search_request;
    using search_logic::threshold_group;

    std::atomic<int> failures = 0;
    std::atomic<int> checks = 0;
    std::mutex report_lock;

    void check(const bool condition, const std::string& what) {
        checks++;
        if (!condition) {
            failures++;
            const std::scoped_lock lock(report_lock);
            std::cerr << "FAIL: " << what << "\n";
        }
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

    // read from the database, because the identifier changed with the rewrite of 2026-08-04: Torso Inc
    // used to be 99 and is now 1, while 99 became AutoReload
    int torso_inc_skill = 0;
    const int MOST_WEAPON_SLOTS = 3;

    struct known_set {
        std::string name;
        // the defence the game shows, 0 when the set has a placeholder piece
        int defence;
        // helmet, plate, gauntlets, waist, leggings
        std::vector<std::string> pieces;
        std::vector<std::pair<std::string, int>> jewels;
        std::vector<std::string> thresholds;
        // the weapon the set is planned for, empty when the note does not say. these sets fill every
        // slot they have, so its slots have to equal the ones the jewels still need. this is the
        // check that would have caught the bow slots being read from the wrong byte
        std::string weapon;
    };

    // every one of these is a gunner set, so the pieces have to be available to a male gunner
    const std::vector<known_set> known_sets = {
        {
            "generic elemental bow", 286,
            {"Kirin Horn X", "Gravios Vest Z", "Gravios Guards Z", "Lava Coat X", "Gravios Leggings Z"},
            {{"RapidChargeJewel", 1}, {"More Guts Jewel", 2}, {"ShortChargeJewel", 4}, {"Guts Jewel", 1}},
            {"Guts", "Focus"},
            // any elemental bow with at least one slot, which is how the note puts it
            ""
        },
        {
            "akantor bow", 284,
            {"Kirin Horn X", "Gravios Vest Z", "Gravios Guards Z", "Ceanataur Coat X", "Gravios Leggings Z"},
            {{"Magazine Jewel", 1}, {"More Guts Jewel", 3}, {"Guts Jewel", 1}, {"Ammo Box Jewel", 2}},
            {"Guts", "Element Attack Up", "Capacity Up", "Defense +20"},
            "Akantor Bow"
        },
        {
            "raw wolf bow", 252,
            {"Lava Helm X", "PupptMastrCostShin", "PupptMastrGlovesShin", "PuppetMasterObiShin", "PuppetMastrSocksShin"},
            {{"More Guts Jewel", 3}, {"ShortChargeJewel", 1}, {"StrongShot Jewel", 2}},
            {"Guts", "NormalS/RapidBow Up", "Focus", "Stealth", "Dragon Res +5"},
            "Crow Bow"
        },
        {
            "pierce diablos bow", 228,
            {"Kushala Snarl S", "Silver Sol Vest Z", "Silver Sol Guards Z", "Lava Coat X", "SilverSolLeggingsZ"},
            {{"RapidChargeJewel", 1}, {"More Guts Jewel", 2}, {"Pierce Jewel", 2}, {"ShortChargeJewel", 1}, {"Guts Jewel", 1}},
            {"PierceS/PierceBow Up", "Focus", "Guts", "Attack Up (Small)"},
            "DiablosKingHornBow"
        },
        {
            "perfect swordfish bow", 278,
            {"Lava Helm X", "Lava Vest X", "Garuga Guards X", "Lava Coat X", "Steadfast Boots Shin"},
            {{"RapidChargeJewel", 1}, {"SpecialAtkJewel+", 2}, {"ShortChargeJewel", 1}, {"Armory Jewel", 5}},
            {"Abnormal Sts Atk Up", "Focus", "Bullet Limit", "Guts"},
            "PerfectSwordfishBow"
        },
        {
            // the fifth piece only has to carry Torso Inc, so the defence depends on which one is
            // chosen and the 180 of the note belongs to a different one than Famitsu Cloth Wrap X
            "dragonhead harp", 0,
            {"Barrage Piercing", "Lava Vest X", "Kirin Gloves X", "Lava Coat X", "Famitsu Cloth Wrap X"},
            {{"RapidChargeJewel", 1}, {"Element Jewel+", 1}, {"More Guts Jewel", 1}, {"Element Jewel", 2}},
            {"Element Attack Up", "Focus", "Capacity Up", "Guts"},
            "Dragonhead Harp III"
        },
        {
            // planned for the Prominence Bow IV. the Ukanlos Flame Bow has no slot and the Devil
            // Blos bow, which the game calls Diasorte Arrow and whose tickets come from the quest
            // One Horned Demon King, has one, so with those two one jewel has to go and Focus falls
            "ukanlos fire", 278,
            {"Kirin Horn X", "Gravios Vest Z", "Blango Guards X", "Lava Coat X", "Blango Leggings X"},
            {{"RapidChargeJewel", 1}, {"More Guts Jewel", 2}, {"Element Jewel", 1}, {"ShortChargeJewel", 4}, {"Guts Jewel", 1}},
            {"Element Attack Up", "Focus", "Guts", "Snow Resistance"},
            "Prominence Bow IV"
        },
    };

    bool same_name(const std::string& left, const std::string& right) {
        return util::string_tools::fold_case(left) == util::string_tools::fold_case(right);
    }

    std::shared_ptr<const data_structures::armor_piece> piece_by_name(const data_structures::game_data& data, const std::string& name) {
        for (const data_structures::armor_piece_record& record : data.get_armor_pieces()) {
            if (!same_name(record.get_piece()->get_name(), name)) {
                continue;
            }
            if (!record.is_male() || !record.is_gunner()) {
                std::cerr << "FAIL: " << name << " is not available to a male gunner\n";
                failures++;
            }
            checks++;
            return record.get_piece();
        }
        return nullptr;
    }

    const data_structures::decoration* decoration_by_name(const data_structures::game_data& data, const std::string& name) {
        for (const data_structures::decoration& jewel : data.get_decorations()) {
            if (same_name(jewel.get_name(), name)) {
                return &jewel;
            }
        }
        return nullptr;
    }

    bool reaches_all_thresholds(const data_structures::armor_set& set, const std::map<int, data_structures::skill_with_thresholds>& all_skills,
                                const std::map<int, data_structures::decoration>& jewels, const std::vector<std::string>& wanted) {
        data_structures::armor_set copy = set;
        copy.finalize(all_skills, jewels);
        for (const std::string& one : wanted) {
            bool reached = false;
            for (const data_structures::skill_threshold& threshold : copy.get_reached_thresholds()) {
                if (threshold.get_name() == one) {
                    reached = true;
                    break;
                }
            }
            if (!reached) {
                return false;
            }
        }
        return true;
    }

    struct placement {
        // -1 when no placement of these jewels yields the wanted skills
        int weapon_slots = -1;
        std::map<int, int> on_plate;
        std::map<int, int> elsewhere;
    };

    /**
     * every jewel either goes into the plate, where torso inc doubles it, or into one of the other
     * pieces. which one it is decides the skill points, so the placement is searched instead of
     * assumed, and the slot rules are the ones the search itself uses.
     */
    bool place(const std::vector<int>& jewel_ids, const size_t next, int plate_slots, int free_1, int free_2, int free_3, const data_structures::armor_set& set,
               const std::map<int, data_structures::skill_with_thresholds>& all_skills, const std::map<int, data_structures::decoration>& jewels, const std::vector<std::string>& wanted,
               placement& out) {
        if (next == jewel_ids.size()) {
            data_structures::armor_set candidate = set;
            candidate.set_plate_decorations(out.on_plate);
            candidate.set_equipped_decorations(out.elsewhere);
            return reaches_all_thresholds(candidate, all_skills, jewels, wanted);
        }
        const int id = jewel_ids.at(next);
        const int size = jewels.at(id).get_slot_size();
        if (size <= plate_slots) {
            out.on_plate[id]++;
            if (place(jewel_ids, next + 1, plate_slots - size, free_1, free_2, free_3, set, all_skills, jewels, wanted, out)) {
                return true;
            }
            if (--out.on_plate[id] == 0) {
                out.on_plate.erase(id);
            }
        }
        if (search_logic::has_space_for_decoration_of_size(size, free_1, free_2, free_3)) {
            int left_1 = free_1;
            int left_2 = free_2;
            int left_3 = free_3;
            search_logic::consume_decoration_slot(size, left_1, left_2, left_3);
            out.elsewhere[id]++;
            if (place(jewel_ids, next + 1, plate_slots, left_1, left_2, left_3, set, all_skills, jewels, wanted, out)) {
                return true;
            }
            if (--out.elsewhere[id] == 0) {
                out.elsewhere.erase(id);
            }
        }
        return false;
    }

    // the fewest weapon slots with which these jewels both fit and give the wanted skills
    placement find_placement(const std::vector<std::shared_ptr<const data_structures::armor_piece>>& pieces, const std::map<int, data_structures::decoration>& jewels, const std::map<int, int>& counts,
                             const std::map<int, data_structures::skill_with_thresholds>& all_skills, const std::vector<std::string>& wanted) {
        // the biggest jewels first, so that a placement that cannot work is abandoned early
        std::vector<int> jewel_ids;
        for (int size = 3; size >= 1; size--) {
            for (const auto& [id, amount] : counts) {
                if (jewels.at(id).get_slot_size() == size) {
                    jewel_ids.insert(jewel_ids.end(), static_cast<size_t>(amount), id);
                }
            }
        }
        for (int weapon_slots = 0; weapon_slots <= MOST_WEAPON_SLOTS; weapon_slots++) {
            const data_structures::armor_set set(pieces.at(0), pieces.at(1), pieces.at(2), pieces.at(3), pieces.at(4), weapon_slots, torso_inc_skill);
            placement found;
            if (place(jewel_ids, 0, set.get_free_plate_slots(), set.get_free_1_slots(), set.get_free_2_slots(), set.get_free_3_slots(), set, all_skills, jewels, wanted, found)) {
                found.weapon_slots = weapon_slots;
                return found;
            }
        }
        return {};
    }
}

namespace {
    // count random records of the list, without repeating one
    std::vector<data_structures::armor_piece_record> pick(std::vector<data_structures::armor_piece_record> records, const size_t count, std::mt19937& random) {
        std::shuffle(records.begin(), records.end(), random);
        records.erase(records.begin() + static_cast<std::ptrdiff_t>(std::min(count, records.size())), records.end());
        return records;
    }

    // the search cuts and groups, the exhaustive search does neither, so on small slices of the real data they must agree
    void check_search_against_exhaustive(const data_structures::game_data& data) {
        const std::vector<std::vector<std::string>> threshold_sets = {{"Guts", "Abnormal Sts Atk Up", "Focus", "Bullet Limit"}, {"Attack Up (Large)"}, {"Attack Up (Large)", "Earplug"},
                                                                  {"Guts", "Focus"}};
        using search_logic::threshold_group;
        const std::vector<std::pair<std::string, threshold_group>> trees = {
            {"Attack Up (Large) and one of Earplug, Guts", threshold_group({"Attack Up (Large)"}, {threshold_group({"Earplug", "Guts"}, {}, 1)}, std::nullopt)},
            {"two of Guts, Focus, Earplug", threshold_group({"Guts", "Focus", "Earplug"}, {}, 2)},
        };
        std::mt19937 random(20261108);
        std::vector<std::shared_ptr<const data_structures::game_data>> slices;
        for (int round = 0; round < 20; round++) {
            std::vector<data_structures::armor_piece_record> chosen;
            for (const data_structures::armor_piece_type type : {data_structures::armor_piece_type::HELMET, data_structures::armor_piece_type::PLATE, data_structures::armor_piece_type::GAUNTLETS,
                                                                 data_structures::armor_piece_type::WAIST, data_structures::armor_piece_type::LEGGINGS}) {
                std::vector<data_structures::armor_piece_record> with_torso_inc;
                std::vector<data_structures::armor_piece_record> without;
                for (const data_structures::armor_piece_record& record : data.get_armor_pieces()) {
                    if (search_logic::is_armor_candidate(record, type, hunter_class::gunner, hunter_sex::male)) {
                        (record.get_piece()->has_torso_inc(torso_inc_skill) != 0 ? with_torso_inc : without).push_back(record);
                    }
                }
                // two of the eight with Torso Inc where the game has such pieces
                const bool torso_inc_slot = type == data_structures::armor_piece_type::GAUNTLETS || type == data_structures::armor_piece_type::WAIST ||
                    type == data_structures::armor_piece_type::LEGGINGS;
                std::vector<data_structures::armor_piece_record> of_type;
                if (torso_inc_slot) {
                    of_type = pick(with_torso_inc, 2, random);
                    for (data_structures::armor_piece_record& record : pick(without, 6, random)) {
                        of_type.push_back(std::move(record));
                    }
                }
                else {
                    without.insert(without.end(), with_torso_inc.begin(), with_torso_inc.end());
                    of_type = pick(without, 8, random);
                }
                check(of_type.size() == 8, "round " + std::to_string(round) + ": fewer than eight pieces of a type");
                chosen.insert(chosen.end(), of_type.begin(), of_type.end());
            }
            slices.push_back(std::make_shared<const data_structures::game_data>(chosen, data.get_decorations(), data.get_skills()));
        }
        std::atomic<int> non_empty = 0;
        std::atomic<int> tree_non_empty = 0;
        // per round first the flat sets, then the trees
        const std::size_t per_round = threshold_sets.size() + trees.size();
        tests::in_parallel(slices.size() * per_round, [&](const std::size_t index) {
            const int round = static_cast<int>(index / per_round);
            const std::size_t which = index % per_round;
            const data_structures::game_data& slice = *slices.at(static_cast<std::size_t>(round));
            const int max_negative = round % 2 == 0 ? 1000 : 0;
            if (which < threshold_sets.size()) {
                const std::vector<std::string>& thresholds = threshold_sets.at(which);
                const search_request request = search_request(threshold_group::all_of(thresholds), hunter_class::gunner, hunter_sex::male)
                                                   .with_weapon_decoration_slots(3)
                                                   .with_max_solutions(20)
                                                   .with_max_negative_thresholds(max_negative);
                const auto expected = search_logic::set_texts(search_logic::search::exhaustive_solutions(slice, request).get_sets(), slice);
                const auto found = search_logic::set_texts(tests::printed_search(slice, request, 4).get_sets(), slice);
                non_empty += expected.empty() ? 0 : 1;
                check(found == expected, "round " + std::to_string(round) + ", " + thresholds.front() + " and " + std::to_string(thresholds.size() - 1) + " more: the search differs from the exhaustive one ("
                      + std::to_string(found.size()) + " against " + std::to_string(expected.size()) + " sets)");
                return;
            }
            const auto& [label, tree] = trees.at(which - threshold_sets.size());
            const search_request request =
                search_request(tree, hunter_class::gunner, hunter_sex::male).with_weapon_decoration_slots(3).with_max_solutions(20).with_max_negative_thresholds(max_negative);
            const search_logic::search_result expected = search_logic::search::exhaustive_solutions(slice, request);
            const search_logic::search_result found = tests::printed_search(slice, request, 4);
            const std::string where = "round " + std::to_string(round) + ", " + label;
            tree_non_empty += expected.get_sets().empty() ? 0 : 1;
            check(search_logic::set_texts(found.get_sets(), slice) == search_logic::set_texts(expected.get_sets(), slice),
                  where + ": the search differs from the exhaustive one (" + std::to_string(found.get_sets().size()) + " against " + std::to_string(expected.get_sets().size()) + " sets)");
            // the best set of the tree is the best of the searches without groups, one per branch
            const search_logic::condition_branches condition = search_logic::condition_branches::of(tree, slice);
            std::optional<int> best_branch_defence;
            for (const std::vector<std::size_t>& branch : condition.get_branches()) {
                std::vector<std::string> names;
                for (const std::size_t threshold_index : branch) {
                    names.push_back(condition.get_thresholds().at(threshold_index).get_name());
                }
                const search_logic::search_result branch_result = tests::printed_search(slice, request.with_condition(threshold_group::all_of(names)).with_max_solutions(1), 4);
                if (!branch_result.get_sets().empty()) {
                    best_branch_defence = std::max(best_branch_defence.value_or(std::numeric_limits<int>::min()), branch_result.get_sets().front().get_final_defence());
                }
            }
            check(found.get_sets().empty() != best_branch_defence.has_value(), where + ": the tree and its branches disagree on whether a set exists");
            if (!found.get_sets().empty() && best_branch_defence.has_value()) {
                check(found.get_sets().front().get_final_defence() == *best_branch_defence, where + ": the best set of the tree has defence " +
                      std::to_string(found.get_sets().front().get_final_defence()) + ", of the branches " + std::to_string(*best_branch_defence));
            }
        });
        // two empty results would agree on anything
        std::cout << "comparisons with solutions: " << non_empty << " of 80\n";
        check(non_empty >= 35, "too few comparisons find a set to prove anything");
        std::cout << "tree comparisons with solutions: " << tree_non_empty << " of 40\n";
        check(tree_non_empty >= 10, "too few tree comparisons find a set to prove anything");
    }
}

namespace {
    // how many different recipes the pieces of this name have
    int recipes_of_piece(const common::sqlite_database& database, const std::string& name) {
        common::sqlite_statement query = database.prepare(
            "select count(distinct m.ARMOR_PIECE_ID || '/' || m.VARIANT) from ARMOR_PIECE_MATERIALS m "
            "join ARMOR_PIECES p on p.ID = m.ARMOR_PIECE_ID where p.NAME = ?");
        query.bind(1, name);
        return query.step() ? query.column_int(0) : 0;
    }

    bool weapon_has_material(const common::sqlite_database& database, const std::string& weapon, const std::string& item, const int amount) {
        common::sqlite_statement query = database.prepare(
            "select count(*) from WEAPON_MATERIALS m join WEAPON w on w.ID = m.WEAPON_ID join ITEM i on i.ID = m.ITEM_ID "
            "where w.NAME = ? and i.NAME = ? and m.AMOUNT = ? and m.KIND = 'forge'");
        query.bind(1, weapon);
        query.bind(2, item);
        query.bind(3, amount);
        return query.step() && query.column_int(0) == 1;
    }

    // the recipe tables are read the way the game reads them
    void check_recipes_read_like_the_game(const common::sqlite_database& database) {
        // record 0 of the armor table
        check(recipes_of_piece(database, "Mafumofu Hood") == 1, "Mafumofu Hood has no recipe");
        // both stood behind a recipe with two key materials
        check(recipes_of_piece(database, "Velociprey Helm S") >= 1, "Velociprey Helm S has no recipe");
        check(recipes_of_piece(database, "Pirate J Hat") >= 1, "Pirate J Hat has no recipe");
        // one recipe from Commendation G and others, one from Comrade Ticket
        check(recipes_of_piece(database, "Comrade Piercing") == 2, "Comrade Piercing has not two recipes");
        // record 0 of the weapon table
        check(weapon_has_material(database, "Buster Sword", "Iron Ore", 3), "Buster Sword is not forged from Iron Ore x3");
    }

    // the recipes of one table by rule and number of key materials, such as "keys 1"
    std::map<std::string, int> recipe_rules(const common::sqlite_database& database, const std::string& recipes) {
        common::sqlite_statement query = database.prepare("select RULE || ' ' || KEYS, count(*) from (" + recipes + ") group by 1");
        std::map<std::string, int> out;
        while (query.step()) {
            out.emplace(query.column_text(0), query.column_int(1));
        }
        return out;
    }

    // which recipes the smithy shows and by which materials
    void check_recipe_rules(const common::sqlite_database& database) {
        using rules = std::map<std::string, int>;
        // 2156 records of the game less the 16 of merged Guild Guard pieces
        check(recipe_rules(database, "select min(RULE) RULE, sum(KEY_MATERIAL) KEYS from ARMOR_PIECE_MATERIALS group by ARMOR_PIECE_ID, VARIANT")
                  == rules({{"always 0", 45}, {"keys 1", 2020}, {"keys 2", 75}}), "the armor recipes have other rules than the game");
        check(recipe_rules(database, "select min(RULE) RULE, sum(KEY_MATERIAL) KEYS from DECORATION_MATERIALS group by DECORATION_ID, VARIANT")
                  == rules({{"keys 1", 111}, {"keys 2", 81}}), "the decoration recipes have other rules than the game");
        // 816 records less the 10 that draw a weapon from a stone
        check(recipe_rules(database, "select min(RULE) RULE, sum(KEY_MATERIAL) KEYS from WEAPON_MATERIALS where KIND <> 'upgrade' group by WEAPON_ID, KIND")
                  == rules({{"always 0", 19}, {"keys 1", 486}, {"keys 2", 41}, {"last_quest 0", 260}}), "the weapon recipes have other rules than the game");
        const auto count = [&](const std::string& sql) {
            common::sqlite_statement query = database.prepare(sql);
            return query.step() ? query.column_int(0) : -1;
        };
        check(count("select count(*) from WEAPON_MATERIALS where KIND = 'upgrade' and (RULE is not null or KEY_MATERIAL)") == 0, "a weapon upgrade has a recipe rule");
        check(count("select count(*) from ARMOR_PIECE_MATERIALS m join ARMOR_PIECES p on p.ID = m.ARMOR_PIECE_ID where p.NAME = 'Mafumofu Hood' and m.RULE <> 'always'") == 0,
              "Mafumofu Hood is not always shown");
        check(count("select count(*) from ARMOR_PIECE_MATERIALS m join ARMOR_PIECES p on p.ID = m.ARMOR_PIECE_ID "
                    "where p.NAME = 'Chrome Metal Boots' and m.KEY_MATERIAL and m.ITEM_ID in (205, 910)") == 2, "Chrome Metal Boots has other key materials");
        check(count("select count(*) from WEAPON_MATERIALS m join WEAPON w on w.ID = m.WEAPON_ID where w.NAME = 'Buster Blade G' and m.RULE = 'last_quest'") > 0,
              "Buster Blade G does not wait for the last quest");
    }

    // the upgrade flags of the recipes of one piece, in variant order
    std::vector<int> upgrade_flags(const common::sqlite_database& database, const std::string& piece) {
        common::sqlite_statement query = database.prepare(
            "select max(m.UPGRADE) from ARMOR_PIECE_MATERIALS m join ARMOR_PIECES p on p.ID = m.ARMOR_PIECE_ID where p.NAME = ? group by m.VARIANT order by m.VARIANT");
        query.bind(1, piece);
        std::vector<int> flags;
        while (query.step()) {
            flags.push_back(query.column_int(0));
        }
        return flags;
    }

    // a Cricket is a material, only a Ticket or Tcket makes a ticket recipe
    void check_crickets_are_no_tickets(const common::sqlite_database& database) {
        check(upgrade_flags(database, "Comrade Piercing") == std::vector<int>({0, 1}), "Comrade Piercing: Emperor Cricket counted as a ticket");
        common::sqlite_statement query = database.prepare(
            "select count(*) from WEAPON_MATERIALS m join WEAPON w on w.ID = m.WEAPON_ID join ITEM i on i.ID = m.ITEM_ID "
            "where w.NAME = 'Decider' and i.NAME = 'Emperor Cricket' and m.KIND = 'ticket'");
        check(query.step() && query.column_int(0) == 0, "Decider: Emperor Cricket counted as a ticket");
    }

    // the class of every weapon, by the counts found in the game data and the bowguns checked in the game
    void check_weapon_classes_on_real_data(const common::sqlite_database& database) {
        const std::vector<std::tuple<bool, int, int>> counts = {
            {false, 0, 176}, {false, 2, 190}, {false, 3, 177}, {false, 4, 162}, {false, 6, 140}, {false, 7, 122}, {false, 8, 95}, {false, 9, 87},
            {true, 1, 103}, {true, 5, 133}, {true, 10, 117}
        };
        int all = 0;
        for (const auto& [ranged, weapon_class, expected] : counts) {
            common::sqlite_statement query = database.prepare("select count(*) from WEAPON where RANGED = ? and CLASS = ?");
            query.bind(1, ranged ? 1 : 0);
            query.bind(2, weapon_class);
            check(query.step() && query.column_int(0) == expected, "weapons of class " + std::to_string(weapon_class) + " are not " + std::to_string(expected));
            all += expected;
        }
        common::sqlite_statement total = database.prepare("select count(*) from WEAPON");
        check(total.step() && total.column_int(0) == all, "some weapon has a class outside the counted ones");
        const std::vector<std::pair<std::string, int>> bowguns = {
            {"Shooter's Barrel", 5}, {"Chronos Grenade", 5}, {"Rajang Barrage", 5}, {"Shakalaka Prized Bow", 5}, {"Absolute Bow", 5}, {"Ukanlos Flame Bow", 5},
            {"Bone Shooter", 1}, {"Ladybug Cannon", 1}, {"Raven Heirloom", 1}, {"Empr Lao-Shan Cannon", 1}
        };
        for (const auto& [name, weapon_class] : bowguns) {
            common::sqlite_statement query = database.prepare("select CLASS from WEAPON where NAME = ? and RANGED");
            query.bind(1, name);
            check(query.step() && query.column_int(0) == weapon_class && !query.step(), name + " is not a ranged weapon of class " + std::to_string(weapon_class));
        }
        common::sqlite_statement upgrades = database.prepare(
            "select count(*) from WEAPON_UPGRADE u join WEAPON f on f.ID = u.FROM_ID join WEAPON t on t.ID = u.TO_ID where f.CLASS in (1, 5) or t.CLASS in (1, 5)");
        check(upgrades.step() && upgrades.column_int(0) == 0, "the weapon upgrade tree holds a bowgun");
    }

    // one entry of the Improve Weapon menu as the game showed it
    struct refit_entry {
        std::string bowgun;
        data_structures::bowgun_state from;
        data_structures::bowgun_state to;
        std::uint64_t price;
    };

    void check_bowgun_refit_on_real_data(const data_structures::weapon_tree& weapons) {
        using enum data_structures::bowgun_attachment;
        using data_structures::bowgun_state;
        const bowgun_state none;
        const std::vector<refit_entry> entries = {
            {"Shooter's Barrel", {1, {long_barrel}}, {2, {long_barrel}}, 270},
            {"Shooter's Barrel", {1, {long_barrel}}, {1, {silencer}}, 270},
            {"Shooter's Barrel", {1, {long_barrel}}, {1, {}}, 10},
            {"Shooter's Barrel", {1, {long_barrel}}, {1, {long_barrel, zoom_scope}}, 90},
            {"Shooter's Barrel", {3, {long_barrel}}, {4, {long_barrel}}, 1350},
            {"Chronos Grenade", {4, {silencer, zoom_scope}}, {4, {zoom_scope}}, 10},
            {"Chronos Grenade", {4, {silencer, zoom_scope}}, {4, {long_barrel, zoom_scope}}, 2055},
            {"Chronos Grenade", {4, {silencer, zoom_scope}}, {4, {silencer}}, 10},
            {"Rajang Barrage", {4, {long_barrel, zoom_scope}}, {4, {silencer, zoom_scope}}, 3000},
            {"Rajang Barrage", {4, {long_barrel, zoom_scope}}, {4, {zoom_scope}}, 10},
            {"Rajang Barrage", {4, {long_barrel, zoom_scope}}, {4, {long_barrel}}, 10},
            {"Bone Shooter", none, {1, {}}, 280},
            {"Bone Shooter", none, {0, {shield}}, 420},
            {"Bone Shooter", none, {0, {power_barrel}}, 420},
            {"Bone Shooter", none, {0, {zoom_scope}}, 140},
            {"Bone Shooter", {3, {}}, {4, {}}, 2100},
            {"Raven Heirloom", {2, {power_barrel, zoom_scope}}, {3, {power_barrel, zoom_scope}}, 7680},
            {"Raven Heirloom", {2, {power_barrel, zoom_scope}}, {2, {shield, zoom_scope}}, 2880},
            {"Raven Heirloom", {2, {power_barrel, zoom_scope}}, {2, {zoom_scope}}, 10},
            {"Raven Heirloom", {2, {power_barrel, zoom_scope}}, {2, {power_barrel}}, 10},
            {"Empr Lao-Shan Cannon", {4, {power_barrel, zoom_scope}}, {4, {shield, zoom_scope}}, 6000},
            {"Empr Lao-Shan Cannon", {4, {power_barrel, zoom_scope}}, {4, {zoom_scope}}, 10},
            {"Empr Lao-Shan Cannon", {4, {power_barrel, zoom_scope}}, {4, {power_barrel}}, 10},
            {"Ladybug Cannon", {2, {shield, zoom_scope}}, {3, {shield, zoom_scope}}, 3200},
            {"Ladybug Cannon", {2, {shield, zoom_scope}}, {2, {zoom_scope}}, 10},
            {"Ladybug Cannon", {2, {shield, zoom_scope}}, {2, {power_barrel, zoom_scope}}, 1200},
            {"Ladybug Cannon", {2, {shield, zoom_scope}}, {2, {shield}}, 10},
        };
        for (const refit_entry& entry : entries) {
            const std::optional<data_structures::weapon> bowgun = weapons.find(entry.bowgun);
            check(bowgun.has_value(), "the database has no weapon named " + entry.bowgun);
            if (!bowgun.has_value()) {
                continue;
            }
            const data_structures::bowgun_refit_cost cost = data_structures::bowgun_refit::cost(bowgun.value(), entry.from, entry.to);
            check(cost.get_steps().size() == 1 && cost.get_price() == entry.price,
                  entry.bowgun + ": a refit costs " + std::to_string(cost.get_price()) + " instead of " + std::to_string(entry.price));
        }
        // the three light bowguns with Bow in their name, from stage 0: level up, silencer, long barrel and zoom scope
        const std::vector<std::pair<std::string, std::array<std::uint64_t, 4>>> fresh = {
            {"Shakalaka Prized Bow", {1310, 1965, 1965, 655}}, {"Absolute Bow", {4000, 6000, 6000, 2000}}, {"Ukanlos Flame Bow", {4000, 6000, 6000, 2000}}
        };
        for (const auto& [name, prices] : fresh) {
            const std::optional<data_structures::weapon> bowgun = weapons.find(name);
            check(bowgun.has_value() && bowgun->get_class() == data_structures::weapon_class::light_bowgun, name + " is no light bowgun");
            if (!bowgun.has_value()) {
                continue;
            }
            const std::array<bowgun_state, 4> targets = {bowgun_state(1, {}), bowgun_state(0, {silencer}), bowgun_state(0, {long_barrel}), bowgun_state(0, {zoom_scope})};
            for (std::size_t at = 0; at < targets.size(); at++) {
                check(data_structures::bowgun_refit::cost(bowgun.value(), none, targets.at(at)).get_price() == prices.at(at), name + ": a refit costs another price");
            }
        }
        // at stage 4 the game offers no level up
        const std::optional<data_structures::weapon> rajang = weapons.find("Rajang Barrage");
        check(rajang.has_value() && throws([&] { (void) data_structures::bowgun_refit::cost(rajang.value(), bowgun_state(4, {}), bowgun_state(5, {})); }),
              "Rajang Barrage levels up past stage 4");
        const std::optional<data_structures::weapon> bow = weapons.find("Hunter's Bow II");
        check(bow.has_value() && bow->get_class() == data_structures::weapon_class::bow, "Hunter's Bow II is no bow");
        check(bow.has_value() && throws([&] { (void) data_structures::bowgun_refit::cost(bow.value(), none, bowgun_state(1, {})); }), "a bow is refitted like a bowgun");
    }

    // names as the game shows them, and the quest counts of the village elder
    void check_quest_names_on_real_data(const common::sqlite_database& database) {
        const std::vector<std::pair<int, std::string>> names = {
            {10104, "The Carnivorous Leader"}, {10302, "The Ruler of the Snow"}, {10501, "A Troublesome Pair"}, {10204, "The Subterranean Glutton"}
        };
        for (const auto& [id, name] : names) {
            common::sqlite_statement query = database.prepare("select NAME from QUESTS where ID = ?");
            query.bind(1, id);
            check(query.step() && query.column_text(0) == name, "quest " + std::to_string(id) + " is not called " + name);
        }
        // the game lists 5, 18 and 18 quests at 1 to 3 stars, at 4 and 6 stars elder dragon quests are not always there
        const std::vector<std::pair<int, int>> counts = {{0, 5}, {1, 18}, {2, 18}};
        for (const auto& [level, expected] : counts) {
            common::sqlite_statement query = database.prepare("select count(*) from QUESTS where ID between ? and ?");
            query.bind(1, 10001 + level * 100);
            query.bind(2, 10099 + level * 100);
            check(query.step() && query.column_int(0) == expected, "the village elder has not " + std::to_string(expected) + " quests at " + std::to_string(level + 1) + " stars");
        }
    }

    // the quests that opened the Felyne stages in the game, with their place in the list of the village elder
    void check_felyne_quests_on_real_data(const common::sqlite_database& database) {
        check(!db::controller::load_felyne_quest(database, 0).has_value(), "stage 0 of the Felyne needs a quest");
        const std::vector<std::tuple<int, std::string, int, int>> stages = {
            {1, "The Carnivorous Leader", 2, 4}, {2, "The Ruler of the Snow", 4, 2}, {3, "A Troublesome Pair", 6, 1}
        };
        for (const auto& [stage, name, stars, position] : stages) {
            const std::optional<data_structures::felyne_quest> quest = db::controller::load_felyne_quest(database, stage);
            check(quest.has_value() && quest->get_name() == name && quest->get_star_level() == stars && quest->get_position() == position,
                  "stage " + std::to_string(stage) + " of the Felyne is not opened by " + name);
        }
    }

    // the game keeps no rank for a piece or decoration, so the database has none either
    // the prices the smithy showed in PPSSPP are half of these
    void check_decoration_prices_on_real_data(const common::sqlite_database& database) {
        const std::vector<std::pair<std::string, int>> seen = {{"Attack Jewel", 400}, {"Fierce Jewel", 750}, {"Strongest Jewel", 900}, {"Defense Jewel", 400},
                                                               {"Turtle Jewel", 750}, {"Steadfast Jewel", 400}, {"Anti-Faint Jewel", 750}};
        for (const auto& [name, price] : seen) {
            common::sqlite_statement query = database.prepare("select PRICE from DECORATIONS where NAME = ?");
            query.bind(1, name);
            check(query.step() && query.column_int(0) == price, name + ": price");
        }
    }

    void check_schema_has_no_ranks(const common::sqlite_database& database) {
        for (const std::string table : {"ARMOR_PIECES", "DECORATIONS"}) {
            common::sqlite_statement query = database.prepare("select count(*) from pragma_table_info(?) where NAME in ('HUNTER_RANK', 'ELDER_RANK')");
            query.bind(1, table);
            check(query.step() && query.column_int(0) == 0, table + " still has a rank column");
        }
    }

    // count and total price of the upgrade steps of a piece, extended ones only when asked
    std::pair<int, int> upgrade_totals(const common::sqlite_database& database, const std::string& piece, const bool extended) {
        common::sqlite_statement query = database.prepare(
            "select count(*), coalesce(sum(u.PRICE), 0) from ARMOR_UPGRADES u join ARMOR_PIECES p on p.ID = u.ARMOR_PIECE_ID where p.NAME = ? and u.EXTENDED <= ?");
        query.bind(1, piece);
        query.bind(2, extended ? 1 : 0);
        return query.step() ? std::make_pair(query.column_int(0), query.column_int(1)) : std::make_pair(-1, -1);
    }

    // price and sphere of one upgrade step, "" when there is no such step
    std::string upgrade_step(const common::sqlite_database& database, const std::string& piece, const int level) {
        common::sqlite_statement query = database.prepare(
            "select u.PRICE || ' ' || i.NAME || ' x' || u.AMOUNT from ARMOR_UPGRADES u join ARMOR_PIECES p on p.ID = u.ARMOR_PIECE_ID join ITEM i on i.ID = u.ITEM_ID "
            "where p.NAME = ? and u.LEVEL = ?");
        query.bind(1, piece);
        query.bind(2, level);
        return query.step() ? query.column_text(0) : "";
    }

    int stored_price(const common::sqlite_database& database, const std::string& piece) {
        common::sqlite_statement query = database.prepare("select PRICE from ARMOR_PIECES where NAME = ?");
        query.bind(1, piece);
        return query.step() ? query.column_int(0) : -1;
    }

    // the values found in the game
    void check_armor_upgrades_on_real_data(const common::sqlite_database& database) {
        check(stored_price(database, "Leather Helm") == 300, "Leather Helm does not cost 300 as stored");
        check(upgrade_totals(database, "Leather Helm", false) == std::make_pair(18, 6322), "Leather Helm: not 18 steps for 6322 without the flag");
        check(upgrade_totals(database, "Leather Helm", true) == std::make_pair(27, 24592), "Leather Helm: not 27 steps for 24592 with the flag");
        check(upgrade_totals(database, "Chain Helm", false) == std::make_pair(17, 5634), "Chain Helm: not 17 steps for 5634 without the flag");
        check(upgrade_totals(database, "Chain Helm", true).second == 24174, "Chain Helm: not 24174 with the flag");
        check(upgrade_step(database, "Giaprey Helm", 1) == "110 Armor Sphere x1", "Giaprey Helm level 1 is not 110 and an Armor Sphere");
        check(upgrade_step(database, "Monoblos Mail", 9) == "668 Armor Sphere+ x1", "Monoblos Mail level 9 is not 668 and an Armor Sphere+");
        check(stored_price(database, "Silence Piercing") == 0, "Silence Piercing does not cost 0");
        // the levels of every piece run from 1 without a gap
        common::sqlite_statement gaps = database.prepare("select count(*) from (select ARMOR_PIECE_ID from ARMOR_UPGRADES group by ARMOR_PIECE_ID having min(LEVEL) <> 1 or max(LEVEL) <> count(*))");
        check(gaps.step() && gaps.column_int(0) == 0, "the upgrade levels of some piece do not run from 1 without a gap");
    }

    // the stages and sexes in which the Felyne sells a piece, as "stage:female" in order
    std::string felyne_offer(const common::sqlite_database& database, const std::string& piece) {
        common::sqlite_statement query = database.prepare(
            "select coalesce(group_concat(o, ' '), '') from (select f.STAGE || ':' || f.FEMALE as o from FELYNE_ARMOR f join ARMOR_PIECES p on p.ID = f.ARMOR_PIECE_ID "
            "where p.NAME = ? order by f.STAGE, f.FEMALE)");
        query.bind(1, piece);
        return query.step() ? query.column_text(0) : "?";
    }

    // the Felyne lists read from lobby_task
    void check_felyne_on_real_data(const common::sqlite_database& database) {
        common::sqlite_statement stages = database.prepare("select count(*) from (select STAGE from FELYNE_WEAPONS group by STAGE having count(distinct WEAPON_ID) = 15)");
        check(stages.step() && stages.column_int(0) == 4, "the Felyne does not sell 15 weapons in each of four stages");
        common::sqlite_statement weapons = database.prepare(
            "select count(distinct w.NAME) from FELYNE_WEAPONS f join WEAPON w on w.ID = f.WEAPON_ID where w.NAME in ('Bone Blade', 'Hunter''s Bow I')");
        check(weapons.step() && weapons.column_int(0) == 2, "the Felyne does not sell Bone Blade and Hunter's Bow I");
        common::sqlite_statement pieces = database.prepare("select count(distinct ARMOR_PIECE_ID) from FELYNE_ARMOR");
        check(pieces.step() && pieces.column_int(0) == 42, "the Felyne does not sell 42 armor pieces");
        check(felyne_offer(database, "Leather Helm") == "0:0 0:1 1:0 1:1 2:0 2:1 3:0 3:1", "Leather Helm is not sold in every stage to both");
        check(felyne_offer(database, "Chain Helm") == "1:0 1:1 2:0 2:1 3:0 3:1", "Chain Helm is not sold from stage 1");
        check(felyne_offer(database, "Silver Metal Boots") == "2:0 2:1 3:0 3:1", "Silver Metal Boots are not sold from stage 2");
        check(felyne_offer(database, "Chrome Metal Coat") == "3:0 3:1", "Chrome Metal Coat is not sold in stage 3 only");
        check(felyne_offer(database, "Pink Metal Boots") == "2:1 3:1", "Pink Metal Boots are not sold to women only");
    }

    int piece_id(const common::sqlite_database& database, const std::string& name) {
        common::sqlite_statement query = database.prepare("select ID from ARMOR_PIECES where NAME = ?");
        query.bind(1, name);
        return query.step() ? query.column_int(0) : -1;
    }

    bool sold_by_felyne(const data_structures::armor_costs& costs, const int piece) {
        return std::ranges::any_of(costs.ways_to_get(piece), [](const data_structures::piece_choice& way) { return way.get_kind() == data_structures::step_kind::felyne; });
    }

    // what armor_costs makes of the real tables
    void check_armor_costs_on_real_data(const common::sqlite_database& database) {
        using data_structures::piece_choice;
        using data_structures::step_kind;
        const data_structures::armor_costs male = db::controller::load_armor_costs(database, false, db::controller::highest_felyne_stage);
        const data_structures::armor_costs female = db::controller::load_armor_costs(database, true, db::controller::highest_felyne_stage);
        const int leather = piece_id(database, "Leather Helm");
        check((male.ways_to_get(leather) == std::vector<piece_choice>{{leather, step_kind::forge, 0}, {leather, step_kind::felyne, 0}}),
              "Leather Helm is not forged or bought");
        check(male.cost_of({leather, step_kind::forge, 0}).get_price() == 150, "Leather Helm is not forged for 150");
        check(male.cost_of({leather, step_kind::felyne, 0}).get_price() == 300, "Leather Helm is not sold for 300");
        const data_structures::armor_upgrade upgrade = male.upgrade_of(leather, 0, false);
        check(upgrade.get_total_price() == 6322 && upgrade.get_max_defence() == 38, "Leather Helm is not upgraded for 6322 up to defence 38");
        // recipes are numbered within their kind, the ticket recipe of a piece is ticket 0
        const int comrade = piece_id(database, "Comrade Piercing");
        check((male.ways_to_get(comrade) == std::vector<piece_choice>{{comrade, step_kind::forge, 0}, {comrade, step_kind::ticket, 0}}),
              "Comrade Piercing is not forge 0 and ticket 0");
        const int pink = piece_id(database, "Pink Metal Boots");
        check(sold_by_felyne(female, pink) && !sold_by_felyne(male, pink), "Pink Metal Boots are not sold to women only");
        const int silence = piece_id(database, "Silence Piercing");
        // price 0 and no recipe in the game, so it can only be owned
        check(male.ways_to_get(silence).empty() && male.cost_of({silence, step_kind::owned, 0}).get_price() == 0, "Silence Piercing can be made or costs something owned");
        // every piece with a recipe can be made, and the smithy charges half the stored price for each recipe
        common::sqlite_statement pieces = database.prepare(
            "select p.ID, p.PRICE, (select count(*) from ARMOR_PIECE_MATERIALS m where m.ARMOR_PIECE_ID = p.ID) from ARMOR_PIECES p order by p.ID");
        int checked = 0;
        int wrong = 0;
        while (pieces.step()) {
            const int id = pieces.column_int(0);
            const auto half = static_cast<std::uint32_t>(pieces.column_int(1)) >> 1;
            int recipes = 0;
            for (const piece_choice& way : male.ways_to_get(id)) {
                if (way.get_kind() == step_kind::forge || way.get_kind() == step_kind::ticket) {
                    recipes++;
                    wrong += male.cost_of(way).get_price() == half ? 0 : 1;
                }
            }
            checked++;
            wrong += (recipes > 0) == (pieces.column_int(2) > 0) ? 0 : 1;
        }
        check(checked > 2000 && wrong == 0, "of the pieces " + std::to_string(wrong) + " have recipes that do not match the table or cost other than half the price");
    }

    // the Felyne sells the list of the hunter's stage only, checked in PPSSPP
    void check_felyne_stage_on_real_data(const common::sqlite_database& database) {
        const auto sold = [&](const bool female, const int stage, const std::string& name) {
            return sold_by_felyne(db::controller::load_armor_costs(database, female, stage), piece_id(database, name));
        };
        check(sold(false, 0, "Leather Helm") && !sold(false, 0, "Chain Helm"), "stage 0 does not sell Leather Helm without Chain Helm");
        check(sold(false, 1, "Battle Helm") && !sold(false, 1, "Dark Metal Boots"), "stage 1 does not sell Battle Helm without Dark Metal Boots");
        check(sold(false, 2, "Silver Metal Boots") && !sold(false, 2, "Chrome Metal Boots"), "stage 2 does not sell Silver Metal Boots without Chrome Metal Boots");
        check(sold(false, 3, "Chrome Metal Boots") && !sold(false, 3, "Pink Metal Boots"), "stage 3 does not sell Chrome Metal Boots to men without Pink Metal Boots");
        check(!sold(true, 1, "Pink Metal Boots") && sold(true, 2, "Pink Metal Boots"), "Pink Metal Boots are not sold to women from stage 2");
        const data_structures::weapon_tree first = db::controller::load_weapon_tree(database, 0);
        check(first.cost({28}, 0, data_structures::step_kind::felyne).get_total_price() == 1000, "Bone Blade is not sold in stage 0");
        for (const int stage : {-1, 4}) {
            bool armor_refused = false;
            bool weapons_refused = false;
            try {
                (void) db::controller::load_armor_costs(database, false, stage);
            } catch (const std::invalid_argument&) {
                armor_refused = true;
            }
            try {
                (void) db::controller::load_weapon_tree(database, stage);
            } catch (const std::invalid_argument&) {
                weapons_refused = true;
            }
            check(armor_refused && weapons_refused, "Felyne stage " + std::to_string(stage) + " is accepted");
        }
    }

    // the weapon tree on the real data: two roots lead to Knockout Dragonsword, Rusted Great Sword has no recipe
    // recipes with amounts and the smithy price, and where weapon paths can start
    void check_decoration_costs_and_starts_on_real_data(const common::sqlite_database& database, const data_structures::weapon_tree& tree) {
        using data_structures::step_kind;
        const data_structures::decoration_costs costs = db::controller::load_decoration_costs(database);
        common::sqlite_statement query = database.prepare("select ID from DECORATIONS where NAME = 'Fierce Jewel'");
        const int fierce = query.step() ? query.column_int(0) : -1;
        check(costs.name_of(fierce) == "Fierce Jewel", "Fierce Jewel: name");
        check(!costs.variants_of(fierce).empty() && !costs.recipe(fierce, costs.variants_of(fierce).front()).empty(), "Fierce Jewel: recipe");
        check(costs.price_of(fierce, costs.variants_of(fierce).front()) == std::optional<std::uint32_t>(375), "Fierce Jewel: 375z at the smithy");
        const auto starts = [&](const std::string& name) { return tree.starts_of(tree.find(name).value().get_id()); };
        check(std::ranges::contains(starts("Fire Dragonsword"), step_kind::forge), "Fire Dragonsword: forged");
        check(starts("Bone Blade") == std::vector<step_kind>({step_kind::forge, step_kind::felyne}), "Bone Blade: forged or bought");
        check(starts("Rusted Great Sword") == std::vector<step_kind>({step_kind::draw}), "Rusted Great Sword: only drawn");
    }

    // the table of FUN_09aa13a8 in lobby_task, read by hand
    void check_weapon_draws_on_real_data(const data_structures::weapon_tree& tree) {
        const std::map<std::string, std::vector<std::string>> expected = {
            {"Flat Ruststone", {"Rusted Great Sword", "Defender", "Buster Sword"}},
            {"Ruststone Rod", {"Rusted Lance", "Bone Javelin", "Iron Lance"}},
            {"Small Ruststone", {"Rusted Sword", "Snake Bite", "Hunter's Dagger"}},
            {"Large Ruststone", {"Rusted Hammer", "Spiked Hammer", "War Hammer"}},
            {"Ruststone", {"Demonlock", "Rapidcaster", "Shotgun (Green)"}},
            {"AncientFlatstone", {"Worn Great Sword", "Carbalite Sword", "Ravager Blade"}},
            {"Ancient StoneRod", {"Worn Spear", "Knight Lance", "Paladin Lance"}},
            {"Sm Ancient Stone", {"Worn Blades", "Odyssey", "Twin Dagger+"}},
            {"Lg Ancient Stone", {"Worn Hammer", "Iron Devil", "Iron Striker"}},
            {"Ancient Stone", {"Island of the Gods", "Meteor Cannon", "Grenade Launcher"}}};
        std::map<std::string, std::vector<std::string>> found;
        std::set<int> stones;
        for (const data_structures::weapon& weapon : tree.get_weapons()) {
            if (const auto draw = tree.draw_of(weapon.get_id())) {
                stones.insert(draw->get_stone().get_item_id());
            }
        }
        for (const int stone : stones) {
            const std::vector<data_structures::weapon_draw> draws = tree.draws_from(stone);
            std::vector<int> chances;
            for (const data_structures::weapon_draw& draw : draws) {
                const auto weapon = std::ranges::find(tree.get_weapons(), draw.get_weapon_id(), &data_structures::weapon::get_id);
                found[draw.get_stone().get_item_name()].push_back(weapon->get_name());
                chances.push_back(draw.get_chance());
            }
            check(chances == std::vector<int>({5, 25, 70}) && draws.front().get_stone().get_amount() == 1, "a stone draws with other chances than the game");
        }
        check(found == expected, "the stones draw other weapons than the game");
    }

    void check_weapon_tree_on_real_data(const data_structures::weapon_tree& tree) {
        const std::optional<data_structures::weapon> knockout = tree.find("Knockout Dragonsword");
        check(knockout.has_value() && knockout->get_id() == 643, "Knockout Dragonsword is not weapon 643");
        if (knockout.has_value()) {
            const std::vector<std::vector<int>> chains = tree.chains_to(knockout->get_id());
            check(chains.size() == 2, "Knockout Dragonsword has " + std::to_string(chains.size()) + " chains instead of 2");
            if (chains.size() == 2) {
                check(chains.at(0).front() == 28 && chains.at(1).front() == 48, "the chains of Knockout Dragonsword do not start at Bone Blade and Bone");
                check(chains.at(0).back() == 643 && chains.at(1).back() == 643, "the chains of Knockout Dragonsword do not end at it");
                const std::uint64_t total = tree.cost(chains.at(0), 0, data_structures::step_kind::forge).get_total_price();
                check(total == 289700, "the path from Bone Blade to Knockout Dragonsword costs " + std::to_string(total) + " instead of 289700");
                // the Felyne asks the full 1000 for Bone Blade where the smithy asks 500
                const std::uint64_t bought = tree.cost(chains.at(0), 0, data_structures::step_kind::felyne).get_total_price();
                check(bought == 290200, "the path from a bought Bone Blade to Knockout Dragonsword costs " + std::to_string(bought) + " instead of 290200");
                check(tree.cost({28}, 0, data_structures::step_kind::felyne).get_total_price() == 1000, "Bone Blade from the Felyne does not cost 1000");
            }
        }
        // --weapon takes the style and the slots from these
        const std::optional<data_structures::weapon> bow = tree.find("Hunter's Bow II");
        check(bow.has_value() && bow->is_ranged(), "Hunter's Bow II is not a ranged weapon");
        const std::optional<data_structures::weapon> impact = tree.find("Iron Impact");
        check(impact.has_value() && !impact->is_ranged() && impact->get_decoration_slots() == 3, "Iron Impact is not a blade weapon with 3 slots");
        const std::optional<data_structures::weapon> rusted = tree.find("Rusted Great Sword");
        check(rusted.has_value() && rusted->get_id() == 44, "Rusted Great Sword is not weapon 44");
        if (rusted.has_value()) {
            check(tree.cost({44}, 0, data_structures::step_kind::owned).get_total_price() == 0, "an owned Rusted Great Sword costs something");
            bool rejected = false;
            try {
                (void) tree.cost({44}, 0, data_structures::step_kind::forge);
            }
            catch (const std::invalid_argument&) {
                rejected = true;
            }
            check(rejected, "Rusted Great Sword can be forged");
        }
        // the fourth and fifth weapon a record of the game upgrades into
        for (const auto& [from, to] : {std::pair("Executioner", "Sword of the Diablos"), {"Kut-Ku Jaw", "Venom Monster"}, {"War Mace", "Bone Axe"}, {"Long Tusk", "Blade Stinger"},
                                       {"Red Saber", "Flame Syphos"}}) {
            const std::vector<std::vector<int>> chains = tree.chains_to(tree.find(to)->get_id());
            check(chains.front().size() > 1 && std::ranges::any_of(chains, [&](const std::vector<int>& chain) { return chain.at(chain.size() - 2) == tree.find(from)->get_id(); }),
                  std::string(from) + " does not upgrade into " + to);
        }
        for (const data_structures::weapon& one : tree.get_weapons()) {
            const std::vector<std::vector<int>> chains = tree.chains_to(one.get_id());
            check(!chains.empty(), one.get_name() + " has no chain");
            for (const std::vector<int>& chain : chains) {
                check(tree.chains_to(chain.front()).size() == 1 && tree.chains_to(chain.front()).front().size() == 1,
                      one.get_name() + ": a chain starts at a weapon with parents");
            }
        }
    }

    // asks the search to stop at the first set it finds
    class stop_at_first : public search_logic::search_listener {
    private:
        std::atomic<bool> stop = false;
        std::atomic<std::size_t> unit_calls = 0;
        std::atomic<std::size_t> unit_count = 0;

    public:
        void message(const std::string&) override {
        }

        void found(const data_structures::armor_set&, const std::string&) override {
            stop = true;
        }

        void unit_done(const std::size_t, const std::size_t count) override {
            unit_calls++;
            unit_count = count;
        }

        [[nodiscard]] bool should_stop() const override {
            return stop;
        }

        [[nodiscard]] std::size_t get_unit_calls() const {
            return unit_calls;
        }

        [[nodiscard]] std::size_t get_unit_count() const {
            return unit_count;
        }
    };

    // a four skill gunner search, stopped at its first set, leaves most of its units undone
    void check_stop_ends_the_search_early(const data_structures::game_data& data) {
        stop_at_first listener;
        const search_logic::search_result result = search_logic::search::find_solutions(
            data,
            search_request(threshold_group::all_of({"Guts", "Abnormal Sts Atk Up", "Focus", "Bullet Limit"}), hunter_class::gunner, hunter_sex::male)
                .with_weapon_decoration_slots(3),
            2, listener);
        check(!result.is_complete(), "a stopped search says it is complete");
        check(listener.get_unit_count() > 0 && listener.get_unit_calls() < listener.get_unit_count(),
              "the stopped search ran " + std::to_string(listener.get_unit_calls()) + " of " + std::to_string(listener.get_unit_count()) + " units");
        const std::vector<data_structures::armor_set>& sets = result.get_sets();
        check(std::is_sorted(sets.begin(), sets.end(), [](const data_structures::armor_set& a, const data_structures::armor_set& b) {
            return a.get_final_defence() > b.get_final_defence();
        }), "the sets of a stopped search are not best first");
    }

    // asks for a stop from its deadline on
    class stop_after : public search_logic::search_listener {
    private:
        const std::chrono::steady_clock::time_point deadline;

    public:
        explicit stop_after(const std::chrono::steady_clock::duration delay) : deadline(std::chrono::steady_clock::now() + delay) {
        }

        void message(const std::string&) override {
        }

        void found(const data_structures::armor_set&, const std::string&) override {
        }

        void unit_done(std::size_t, std::size_t) override {
        }

        [[nodiscard]] bool should_stop() const override {
            return std::chrono::steady_clock::now() >= deadline;
        }

        [[nodiscard]] std::chrono::steady_clock::time_point get_deadline() const {
            return deadline;
        }
    };

    // a wide search ran 57 s without a stop and 35 s after one
    void check_stop_takes_under_five_seconds(const data_structures::game_data& data) {
        stop_after listener(std::chrono::seconds(2));
        const search_logic::search_result result = search_logic::search::find_solutions(
            data, search_request(threshold_group::all_of({"Guts"}), hunter_class::blademaster, hunter_sex::male).with_weapon_decoration_slots(3).with_max_solutions(1000000), 0,
            listener);
        const auto late = std::chrono::steady_clock::now() - listener.get_deadline();
        check(!result.is_complete(), "the stopped wide search says it is complete");
        // the bound holds on a slower machine under ctest -j too, the window measured 0.4 to 0.7 s on 2026-11-22
        check(late < std::chrono::seconds(5),
              "the wide search ended " + std::to_string(std::chrono::duration_cast<std::chrono::milliseconds>(late).count()) + " ms after the stop");
    }

    bool has_piece(const data_structures::game_data& data, const std::string& name) {
        return std::ranges::any_of(data.get_armor_pieces(), [&name](const data_structures::armor_piece_record& record) {
            return record.get_piece()->get_name() == name;
        });
    }

    // a material leaves out only what every recipe needs it for
    void check_exclusion_on_real_recipes(const common::sqlite_database& database, const data_structures::game_data& data) {
        const data_structures::recipe_book recipes = db::controller::load_recipe_book(database);
        const auto without = [&](std::vector<std::string> materials) {
            return search_logic::apply_exclusions(data, recipes, data_structures::exclusions({}, {}, std::move(materials), data_structures::exclusions::LOWEST_RARITY,
                                                                                              data_structures::exclusions::HIGHEST_RARITY));
        };
        check(has_piece(data, "Comrade Piercing"), "Comrade Piercing is missing from the game data");
        check(has_piece(without({"Commendation G"}), "Comrade Piercing"), "Comrade Piercing left out although a Comrade Ticket makes it");
        check(!has_piece(without({"Commendation G", "Comrade Ticket"}), "Comrade Piercing"), "Comrade Piercing kept without both of its recipes");
        check(recipes.unknown_item_names({"Iron Ore", "Iron Oar"}) == std::vector<std::string>({"Iron Oar"}), "the item names are not read from the database");
    }
}

namespace {
    // the amount of a resistance skill is read from the threshold name, so every real one has to be readable
    void check_resistance_skills_on_real_data(const std::map<int, data_structures::skill_with_thresholds>& all_skills) {
        namespace names = data_structures::skill_names;
        for (const std::string& name : {names::ALL_RESIST, names::FIRE_RES, names::WATER_RES, names::THUNDER_RES, names::ICE_RES, names::DRAGON_RES}) {
            const auto skill = std::ranges::find_if(all_skills, [&name](const auto& entry) { return entry.second.get_name() == name; });
            check(skill != all_skills.end(), "the database has no skill named " + name);
            if (skill == all_skills.end()) {
                continue;
            }
            for (const data_structures::skill_threshold& threshold : *skill->second.get_skill_thresholds()) {
                check(threshold.get_value() == 0 || util::string_tools::trailing_signed_number(threshold.get_name()).has_value(),
                      "threshold " + threshold.get_name() + " of " + name + " does not end in a signed number");
            }
        }
    }
}

int main() {
    const std::string& variable = common::database_location::variable();
    const char* file = std::getenv(variable.c_str());
    if (file == nullptr || *file == '\0' || !std::filesystem::is_regular_file(file)) {
        std::cout << "SKIPPED: known_sets needs the game data, set " << variable << " to the file setsmith-import writes\n";
        // ctest reads 77 as a skipped test
        return 77;
    }

    try {
        const common::sqlite_database database = common::sqlite_database::open_read_only(file);
        const data_structures::game_data data = db::controller::load_game_data(database);
        const data_structures::weapon_tree weapons = db::controller::load_weapon_tree(database, db::controller::highest_felyne_stage);
        const std::map<int, data_structures::skill_with_thresholds>& all_skills = data.get_skills();

        {
            bool found = false;
            for (const auto& [id, skill] : all_skills) {
                if (skill.get_name() == data_structures::skill_names::TORSO_INC) {
                    torso_inc_skill = id;
                    found = true;
                }
            }
            check(found, "the database has no skill named Torso Inc");
            // the game gives Torso Inc no threshold, so a search must not accept it as a desired one
            check(data.unknown_threshold_names({data_structures::skill_names::TORSO_INC}) == std::vector<std::string>{data_structures::skill_names::TORSO_INC},
                  "Torso Inc is a threshold a search can ask for");
        }

        for (const known_set& one : known_sets) {
            std::vector<std::shared_ptr<const data_structures::armor_piece>> pieces;
            for (const std::string& name : one.pieces) {
                std::shared_ptr<const data_structures::armor_piece> piece = piece_by_name(data, name);
                check(piece != nullptr, one.name + ": the database has no piece named " + name);
                if (piece == nullptr) {
                    break;
                }
                pieces.push_back(std::move(piece));
            }
            if (pieces.size() != 5) {
                continue;
            }
            // the jewels of this set, read by name so that a renamed decoration is caught as well
            std::map<int, data_structures::decoration> jewels;
            std::map<int, int> counts;
            bool all_jewels = true;
            for (const auto& [name, amount] : one.jewels) {
                const data_structures::decoration* jewel = decoration_by_name(data, name);
                if (jewel == nullptr) {
                    check(false, one.name + ": the database has no decoration named " + name);
                    all_jewels = false;
                    continue;
                }
                jewels.emplace(jewel->get_id(), *jewel);
                counts[jewel->get_id()] += amount;
            }
            if (!all_jewels) {
                continue;
            }
            const data_structures::armor_set set(pieces.at(0), pieces.at(1), pieces.at(2), pieces.at(3), pieces.at(4), 0, torso_inc_skill);
            if (one.defence > 0) {
                check(set.get_sum_defence() == one.defence,
                      one.name + ": defence " + std::to_string(set.get_sum_defence()) + " instead of " + std::to_string(one.defence));
            }

            // one check for the whole claim: these jewels fit into this set and give exactly these skills
            const placement found = find_placement(pieces, jewels, counts, all_skills, one.thresholds);
            const int failures_before = failures;
            check(found.weapon_slots >= 0, one.name + ": no placement of the jewels within " + std::to_string(MOST_WEAPON_SLOTS) + " weapon slots reaches every skill of the set");

            if (!one.weapon.empty() && found.weapon_slots >= 0) {
                const std::optional<data_structures::weapon> found_weapon = weapons.find(one.weapon);
                const std::optional<int> slots = found_weapon.transform(&data_structures::weapon::get_decoration_slots);
                if (!slots.has_value()) {
                    check(false, one.name + ": the database has no weapon named " + one.weapon);
                }
                else {
                    check(slots.value() == found.weapon_slots,
                          one.name + ": " + one.weapon + " has " + std::to_string(slots.value()) + " slots, the jewels need " + std::to_string(found.weapon_slots));
                }
            }

            // a reached Dragon Res +5 has to raise the dragon resistance by five
            if (found.weapon_slots >= 0 && std::ranges::find(one.thresholds, std::string("Dragon Res +5")) != one.thresholds.end()) {
                data_structures::armor_set placed(pieces.at(0), pieces.at(1), pieces.at(2), pieces.at(3), pieces.at(4), found.weapon_slots, torso_inc_skill);
                placed.set_plate_decorations(found.on_plate);
                placed.set_equipped_decorations(found.elsewhere);
                placed.finalize(all_skills, jewels);
                check(placed.get_dragon_resistance_from_skills() == 5,
                      one.name + ": Dragon Res +5 adds " + std::to_string(placed.get_dragon_resistance_from_skills()) + " dragon resistance");
            }

            std::cout << (failures == failures_before ? "ok   " : "     ") << one.name << ": defence " << set.get_sum_defence() << ", torso inc " << (set.has_torso_inc() ? "yes" : "no")
                      << ", weapon slots needed " << found.weapon_slots << ", jewels on the plate " << found.on_plate.size() << "\n";
        }
        check_resistance_skills_on_real_data(all_skills);
        check_search_against_exhaustive(data);
        check_stop_ends_the_search_early(data);
        check_stop_takes_under_five_seconds(data);
        check_recipes_read_like_the_game(database);
        check_recipe_rules(database);
        check_exclusion_on_real_recipes(database, data);
        check_schema_has_no_ranks(database);
        check_decoration_prices_on_real_data(database);
        check_crickets_are_no_tickets(database);
        check_weapon_classes_on_real_data(database);
        check_bowgun_refit_on_real_data(weapons);
        check_quest_names_on_real_data(database);
        check_felyne_quests_on_real_data(database);
        check_weapon_tree_on_real_data(weapons);
        check_decoration_costs_and_starts_on_real_data(database, weapons);
        check_weapon_draws_on_real_data(weapons);
        check_armor_upgrades_on_real_data(database);
        check_felyne_on_real_data(database);
        check_felyne_stage_on_real_data(database);
        check_armor_costs_on_real_data(database);
        common::sqlite_statement version = database.prepare("PRAGMA user_version");
        check(version.step() && version.column_int(0) == common::SCHEMA_VERSION, "the database is not of the schema version the searcher reads");
    }
    catch (const std::exception& exception) {
        std::cerr << "Error: " << exception.what() << std::endl;
        return 1;
    }

    std::cout << checks - failures << "/" << checks << " checks passed\n";
    return failures == 0 ? 0 : 1;
}
