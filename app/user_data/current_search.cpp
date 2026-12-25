#include "current_search.h"

#include <algorithm>
#include <array>
#include <cstddef>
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

user_data::current_search::current_search(common::sqlite_database database) : database(std::move(database)) {
}

user_data::current_search user_data::current_search::open(const std::filesystem::path& file) {
    return current_search(user_file::open(file));
}

void user_data::current_search::save_current(const search_conditions& conditions) {
    in_transaction(database, [&] {
        database.execute("DELETE FROM CURRENT_SEARCH_NAMES; DELETE FROM CURRENT_CONDITION; DELETE FROM CURRENT_SEARCH");
        common::sqlite_statement insert = database.prepare(
            "INSERT INTO CURRENT_SEARCH (ID, BLADEMASTER, MALE, WEAPON_DECORATION_SLOTS, WEAPON_NAME, MIN_RARITY, MAX_RARITY, MAX_NEGATIVE_THRESHOLDS, MAX_SOLUTIONS, "
            "ONLY_REACHABLE) VALUES (1, ?, ?, ?, ?, ?, ?, ?, ?, ?)");
        bind_conditions(insert, 1, conditions);
        run(std::move(insert));
        (void) write_group([&](const int node, const std::optional<int> parent, const int position, const bool is_group, const std::string& node_name,
                               const std::optional<std::size_t> at_least, const bool enabled) {
            common::sqlite_statement row = database.prepare(
                "INSERT INTO CURRENT_CONDITION (NODE, PARENT, POSITION, IS_GROUP, NAME, AT_LEAST, ENABLED) VALUES (?, ?, ?, ?, ?, ?, ?)");
            bind_node(row, 1, node, parent, position, is_group, node_name, at_least, enabled);
            run(std::move(row));
        }, conditions.get_condition(), 0, std::nullopt, 0);
        for (const auto& [kind, names] : name_lists(conditions)) {
            for (size_t position = 0; position < names->size(); position++) {
                common::sqlite_statement name = database.prepare("INSERT INTO CURRENT_SEARCH_NAMES (KIND, POSITION, NAME) VALUES (?, ?, ?)");
                name.bind(1, *kind);
                name.bind(2, static_cast<int>(position));
                name.bind(3, names->at(position));
                run(std::move(name));
            }
        }
    });
}

std::optional<user_data::search_conditions> user_data::current_search::load_current() const {
    common::sqlite_statement query = database.prepare(
        "SELECT BLADEMASTER, MALE, WEAPON_DECORATION_SLOTS, WEAPON_NAME, MIN_RARITY, MAX_RARITY, MAX_NEGATIVE_THRESHOLDS, MAX_SOLUTIONS, ONLY_REACHABLE "
        "FROM CURRENT_SEARCH WHERE ID = 1");
    if (!query.step()) {
        return std::nullopt;
    }
    const auto nodes = [this](const std::string& where) {
        return database.prepare("SELECT NODE, IS_GROUP, NAME, AT_LEAST, ENABLED FROM CURRENT_CONDITION WHERE " + where + " ORDER BY POSITION");
    };
    user_data::condition_group condition = read_tree(nodes("PARENT IS NULL"), [&nodes](const int node) {
        common::sqlite_statement children = nodes("PARENT = ?");
        children.bind(1, node);
        return children;
    });
    return conditions_of_row(query, std::move(condition), [this](const std::string& kind) {
        common::sqlite_statement names_query = database.prepare("SELECT NAME FROM CURRENT_SEARCH_NAMES WHERE KIND = ? ORDER BY POSITION");
        names_query.bind(1, kind);
        std::vector<std::string> names;
        while (names_query.step()) {
            names.push_back(names_query.column_text(0));
        }
        return names;
    });
}
