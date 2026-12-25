#include "saved_searches.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <format>
#include <ranges>
#include <set>
#include <functional>
#include <map>
#include <optional>
#include <stdexcept>
#include <utility>
#include <variant>

#include "condition_group.h"
#include "newer_file_error.h"
#include "store_rows.h"
#include "user_file.h"

using namespace user_data::store_rows;

user_data::saved_searches::saved_searches(common::sqlite_database database) : database(std::move(database)) {
}

user_data::saved_searches user_data::saved_searches::open(const std::filesystem::path& file) {
    return saved_searches(user_file::open(file));
}

int user_data::saved_searches::save(const std::string& saved_at, const std::string& name, const search_conditions& conditions, const std::vector<saved_set>& sets) {
    int id = 0;
    in_transaction(database, [&] {
        common::sqlite_statement insert = database.prepare(
            "INSERT INTO SAVED_SEARCHES (SAVED_AT, BLADEMASTER, MALE, WEAPON_DECORATION_SLOTS, WEAPON_NAME, MIN_RARITY, MAX_RARITY, MAX_NEGATIVE_THRESHOLDS, MAX_SOLUTIONS, ONLY_REACHABLE, "
            "NAME) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?) RETURNING ID");
        insert.bind(1, saved_at);
        bind_conditions(insert, 2, conditions);
        insert.bind(11, name);
        if (!insert.step()) {
            throw std::runtime_error("Saving a search gave no id");
        }
        id = insert.column_int(0);
        while (insert.step()) {
        }

        (void) write_group([&](const int node, const std::optional<int> parent, const int position, const bool is_group, const std::string& node_name,
                               const std::optional<std::size_t> at_least, const bool enabled) {
            common::sqlite_statement row = database.prepare(
                "INSERT INTO SEARCH_CONDITION (SEARCH_ID, NODE, PARENT, POSITION, IS_GROUP, NAME, AT_LEAST, ENABLED) VALUES (?, ?, ?, ?, ?, ?, ?, ?)");
            row.bind(1, id);
            bind_node(row, 2, node, parent, position, is_group, node_name, at_least, enabled);
            run(std::move(row));
        }, conditions.get_condition(), 0, std::nullopt, 0);
        for (const auto& [kind, names] : name_lists(conditions)) {
            for (size_t position = 0; position < names->size(); position++) {
                common::sqlite_statement name = database.prepare("INSERT INTO SEARCH_NAMES (SEARCH_ID, KIND, POSITION, NAME) VALUES (?, ?, ?, ?)");
                name.bind(1, id);
                name.bind(2, *kind);
                name.bind(3, static_cast<int>(position));
                name.bind(4, names->at(position));
                run(std::move(name));
            }
        }

        for (const auto& [position, set] : std::views::enumerate(sets)) {
            common::sqlite_statement row = database.prepare(
                "INSERT INTO SAVED_SETS (SEARCH_ID, POSITION, HELMET, PLATE, GAUNTLETS, WAIST, LEGGINGS, WEAPON_DECORATION_SLOTS, FREE_1_SLOTS, FREE_2_SLOTS, FREE_3_SLOTS, "
                "FREE_PLATE_SLOTS) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)");
            row.bind(1, id);
            row.bind(2, static_cast<int>(position));
            for (int piece = 0; piece < 5; piece++) {
                row.bind(3 + piece, set.get_pieces().at(piece));
            }
            row.bind(8, set.get_weapon_decoration_slots());
            row.bind(9, set.get_free_1_slots());
            row.bind(10, set.get_free_2_slots());
            row.bind(11, set.get_free_3_slots());
            row.bind(12, set.get_free_plate_slots());
            run(std::move(row));

            for (const bool on_plate : {false, true}) {
                for (const auto& [name, count] : on_plate ? set.get_plate_decorations() : set.get_equipped_decorations()) {
                    common::sqlite_statement decoration = database.prepare(
                        "INSERT INTO SET_DECORATIONS (SEARCH_ID, SET_POSITION, ON_PLATE, NAME, COUNT) VALUES (?, ?, ?, ?, ?)");
                    decoration.bind(1, id);
                    decoration.bind(2, static_cast<int>(position));
                    decoration.bind(3, on_plate ? 1 : 0);
                    decoration.bind(4, name);
                    decoration.bind(5, count);
                    run(std::move(decoration));
                }
            }
            for (const auto& [index, name] : std::views::enumerate(set.get_reached_thresholds())) {
                common::sqlite_statement threshold = database.prepare("INSERT INTO SET_THRESHOLDS (SEARCH_ID, SET_POSITION, POSITION, NAME) VALUES (?, ?, ?, ?)");
                threshold.bind(1, id);
                threshold.bind(2, static_cast<int>(position));
                threshold.bind(3, static_cast<int>(index));
                threshold.bind(4, name);
                run(std::move(threshold));
            }
        }
    });
    return id;
}

std::vector<std::string> user_data::saved_searches::read_names(const int id, const std::string& kind) const {
    common::sqlite_statement query = database.prepare("SELECT NAME FROM SEARCH_NAMES WHERE SEARCH_ID = ? AND KIND = ? ORDER BY POSITION");
    query.bind(1, id);
    query.bind(2, kind);
    std::vector<std::string> names;
    while (query.step()) {
        names.push_back(query.column_text(0));
    }
    return names;
}

user_data::search_conditions user_data::saved_searches::read_conditions(const int id) const {
    common::sqlite_statement query = database.prepare(
        "SELECT BLADEMASTER, MALE, WEAPON_DECORATION_SLOTS, WEAPON_NAME, MIN_RARITY, MAX_RARITY, MAX_NEGATIVE_THRESHOLDS, MAX_SOLUTIONS, ONLY_REACHABLE FROM SAVED_SEARCHES WHERE ID = ?");
    query.bind(1, id);
    if (!query.step()) {
        throw std::runtime_error(std::format("No saved search with id {}", id));
    }
    const auto nodes = [this, id](const std::string& where) {
        common::sqlite_statement nodes_query = database.prepare("SELECT NODE, IS_GROUP, NAME, AT_LEAST, ENABLED FROM SEARCH_CONDITION WHERE SEARCH_ID = ? AND " + where +
                                                                " ORDER BY POSITION");
        nodes_query.bind(1, id);
        return nodes_query;
    };
    user_data::condition_group condition = read_tree(nodes("PARENT IS NULL"), [&nodes](const int node) {
        common::sqlite_statement children = nodes("PARENT = ?");
        children.bind(2, node);
        return children;
    });
    return conditions_of_row(query, std::move(condition), [this, id](const std::string& kind) { return read_names(id, kind); });
}

std::vector<user_data::saved_set> user_data::saved_searches::read_sets(const int id) const {
    common::sqlite_statement query = database.prepare(
        "SELECT POSITION, HELMET, PLATE, GAUNTLETS, WAIST, LEGGINGS, WEAPON_DECORATION_SLOTS, FREE_1_SLOTS, FREE_2_SLOTS, FREE_3_SLOTS, FREE_PLATE_SLOTS "
        "FROM SAVED_SETS WHERE SEARCH_ID = ? ORDER BY POSITION");
    query.bind(1, id);
    std::vector<saved_set> sets;
    while (query.step()) {
        const int position = query.column_int(0);
        std::array<std::vector<saved_set::decoration_count>, 2> decorations;
        // in the order they were saved
        common::sqlite_statement decoration_query = database.prepare("SELECT ON_PLATE, NAME, COUNT FROM SET_DECORATIONS WHERE SEARCH_ID = ? AND SET_POSITION = ? ORDER BY rowid");
        decoration_query.bind(1, id);
        decoration_query.bind(2, position);
        while (decoration_query.step()) {
            decorations.at(decoration_query.column_int(0) != 0 ? 1 : 0).emplace_back(decoration_query.column_text(1), decoration_query.column_int(2));
        }
        std::vector<std::string> thresholds;
        common::sqlite_statement threshold_query = database.prepare("SELECT NAME FROM SET_THRESHOLDS WHERE SEARCH_ID = ? AND SET_POSITION = ? ORDER BY POSITION");
        threshold_query.bind(1, id);
        threshold_query.bind(2, position);
        while (threshold_query.step()) {
            thresholds.push_back(threshold_query.column_text(0));
        }
        sets.emplace_back(std::array<std::string, 5>{query.column_text(1), query.column_text(2), query.column_text(3), query.column_text(4), query.column_text(5)},
                          query.column_int(6), std::move(decorations.at(0)), std::move(decorations.at(1)), query.column_int(7), query.column_int(8), query.column_int(9),
                          query.column_int(10), std::move(thresholds));
    }
    return sets;
}

std::vector<user_data::search_summary> user_data::saved_searches::list() const {
    common::sqlite_statement query = database.prepare("SELECT ID, SAVED_AT, NAME FROM SAVED_SEARCHES ORDER BY SAVED_AT DESC, ID DESC");
    std::vector<search_summary> summaries;
    while (query.step()) {
        const int id = query.column_int(0);
        common::sqlite_statement count = database.prepare("SELECT COUNT(*) FROM SAVED_SETS WHERE SEARCH_ID = ?");
        count.bind(1, id);
        (void) count.step();
        summaries.emplace_back(id, query.column_text(1), query.column_text(2), read_conditions(id), static_cast<std::size_t>(count.column_int(0)));
    }
    return summaries;
}

std::optional<user_data::saved_search> user_data::saved_searches::load(const int id) const {
    common::sqlite_statement query = database.prepare("SELECT SAVED_AT, NAME FROM SAVED_SEARCHES WHERE ID = ?");
    query.bind(1, id);
    if (!query.step()) {
        return std::nullopt;
    }
    return saved_search(id, query.column_text(0), query.column_text(1), read_conditions(id), read_sets(id));
}

void user_data::saved_searches::rename(const int id, const std::string& name) {
    common::sqlite_statement statement = database.prepare("UPDATE SAVED_SEARCHES SET NAME = ? WHERE ID = ?");
    statement.bind(1, name);
    statement.bind(2, id);
    run(std::move(statement));
}

void user_data::saved_searches::remove(const int id) {
    common::sqlite_statement statement = database.prepare("DELETE FROM SAVED_SEARCHES WHERE ID = ?");
    statement.bind(1, id);
    run(std::move(statement));
}

