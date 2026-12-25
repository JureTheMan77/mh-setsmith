#include "goal_records.h"

#include <algorithm>
#include <array>
#include <cstddef>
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

namespace {
    // the names GOAL_WAYS.START_KIND holds
    const std::array<std::pair<data_structures::step_kind, std::string>, 5> start_kind_names = {{
        {data_structures::step_kind::owned, "owned"},
        {data_structures::step_kind::forge, "forge"},
        {data_structures::step_kind::ticket, "ticket"},
        {data_structures::step_kind::felyne, "felyne"},
        {data_structures::step_kind::draw, "draw"},
    }};

    // the names GOAL_WAYS.ROW_KIND holds
    const std::array<std::pair<user_data::cost_row_kind, std::string>, 3> row_kind_names = {{
        {user_data::cost_row_kind::piece, "piece"},
        {user_data::cost_row_kind::decoration, "decoration"},
        {user_data::cost_row_kind::weapon, "weapon"},
    }};

    std::string start_kind_text(const data_structures::step_kind kind) {
        const auto found = std::ranges::find(start_kind_names, kind, &std::pair<data_structures::step_kind, std::string>::first);
        if (found == start_kind_names.end()) {
            throw std::invalid_argument("A way does not start with an upgrade");
        }
        return found->second;
    }

    data_structures::step_kind start_kind_of(const std::string& text) {
        const auto found = std::ranges::find(start_kind_names, text, &std::pair<data_structures::step_kind, std::string>::second);
        if (found == start_kind_names.end()) {
            throw std::runtime_error("The user data names an unknown way: " + text);
        }
        return found->first;
    }

    std::string row_kind_text(const user_data::cost_row_kind kind) {
        return std::ranges::find(row_kind_names, kind, &std::pair<user_data::cost_row_kind, std::string>::first)->second;
    }

    user_data::cost_row_kind row_kind_of(const std::string& text) {
        const auto found = std::ranges::find(row_kind_names, text, &std::pair<user_data::cost_row_kind, std::string>::second);
        if (found == row_kind_names.end()) {
            throw std::runtime_error("The user data names an unknown row: " + text);
        }
        return found->first;
    }

    // the row's old way and chain go, names regardless of case
    void write_goal_way(common::sqlite_database& database, const int id, const user_data::named_row_way& way) {
        common::sqlite_statement old_way = database.prepare("DELETE FROM GOAL_WAYS WHERE GOAL_ID = ? AND ROW_KIND = ? AND ROW_NAME = ? COLLATE NOCASE");
        old_way.bind(1, id);
        old_way.bind(2, row_kind_text(way.get_kind()));
        old_way.bind(3, way.get_row_name());
        run(std::move(old_way));
        if (way.get_kind() == user_data::cost_row_kind::weapon) {
            common::sqlite_statement old_chain = database.prepare("DELETE FROM GOAL_WAY_CHAINS WHERE GOAL_ID = ? AND ROW_NAME = ? COLLATE NOCASE");
            old_chain.bind(1, id);
            old_chain.bind(2, way.get_row_name());
            run(std::move(old_chain));
        }
        common::sqlite_statement insert = database.prepare("INSERT INTO GOAL_WAYS (GOAL_ID, ROW_KIND, ROW_NAME, START_KIND, VARIANT, START_INDEX) VALUES (?, ?, ?, ?, ?, ?)");
        insert.bind(1, id);
        insert.bind(2, row_kind_text(way.get_kind()));
        insert.bind(3, way.get_row_name());
        insert.bind_null(6);
        if (const auto* piece = std::get_if<user_data::named_piece_way>(&way.get_way())) {
            insert.bind(4, start_kind_text(piece->get_kind()));
            insert.bind(5, piece->get_variant());
        }
        else if (const auto* recipe = std::get_if<int>(&way.get_way())) {
            insert.bind_null(4);
            insert.bind(5, *recipe);
        }
        else {
            const auto& path = std::get<user_data::named_weapon_path>(way.get_way());
            insert.bind(4, start_kind_text(path.get_start()));
            insert.bind(5, 0);
            insert.bind(6, static_cast<int>(path.get_start_index()));
            for (const auto& [position, name] : std::views::enumerate(path.get_chain())) {
                common::sqlite_statement link = database.prepare("INSERT INTO GOAL_WAY_CHAINS (GOAL_ID, ROW_NAME, POSITION, NAME) VALUES (?, ?, ?, ?)");
                link.bind(1, id);
                link.bind(2, way.get_row_name());
                link.bind(3, static_cast<int>(position));
                link.bind(4, name);
                run(std::move(link));
            }
        }
        run(std::move(insert));
    }

    void write_goal_bowgun_target(common::sqlite_database& database, const int id, const std::string& weapon_name, const data_structures::bowgun_state& target) {
        common::sqlite_statement old_target = database.prepare("DELETE FROM GOAL_BOWGUN_TARGETS WHERE GOAL_ID = ? AND WEAPON_NAME = ? COLLATE NOCASE");
        old_target.bind(1, id);
        old_target.bind(2, weapon_name);
        run(std::move(old_target));
        common::sqlite_statement insert = database.prepare("INSERT INTO GOAL_BOWGUN_TARGETS (GOAL_ID, WEAPON_NAME, STAGE, ATTACHMENTS) VALUES (?, ?, ?, ?)");
        insert.bind(1, id);
        insert.bind(2, weapon_name);
        insert.bind(3, target.get_stage());
        insert.bind(4, attachments_text(target));
        run(std::move(insert));
    }
}

user_data::goal_records::goal_records(common::sqlite_database database) : database(std::move(database)) {
}

user_data::goal_records user_data::goal_records::open(const std::filesystem::path& file) {
    return goal_records(user_file::open(file));
}

int user_data::goal_records::add_goal(const std::string& saved_at, const std::string& name, const goal_content& content) {
    int id = 0;
    in_transaction(database, [&] {
        const saved_set& set = content.get_set();
        common::sqlite_statement insert = database.prepare(
            "INSERT INTO GOALS (SAVED_AT, NAME, BLADEMASTER, MALE, HELMET, PLATE, GAUNTLETS, WAIST, LEGGINGS, WEAPON_DECORATION_SLOTS, FREE_1_SLOTS, FREE_2_SLOTS, "
            "FREE_3_SLOTS, FREE_PLATE_SLOTS, WEAPON_NAME) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?) RETURNING ID");
        insert.bind(1, saved_at);
        insert.bind(2, name);
        insert.bind(3, content.is_blademaster() ? 1 : 0);
        insert.bind(4, content.is_male() ? 1 : 0);
        for (int piece = 0; piece < 5; piece++) {
            insert.bind(5 + piece, set.get_pieces().at(piece));
        }
        insert.bind(10, set.get_weapon_decoration_slots());
        insert.bind(11, set.get_free_1_slots());
        insert.bind(12, set.get_free_2_slots());
        insert.bind(13, set.get_free_3_slots());
        insert.bind(14, set.get_free_plate_slots());
        insert.bind(15, content.get_weapon_name());
        if (!insert.step()) {
            throw std::runtime_error("Saving a goal gave no id");
        }
        id = insert.column_int(0);
        while (insert.step()) {
        }

        for (const bool on_plate : {false, true}) {
            for (const auto& [decoration_name, count] : on_plate ? set.get_plate_decorations() : set.get_equipped_decorations()) {
                common::sqlite_statement decoration = database.prepare("INSERT INTO GOAL_DECORATIONS (GOAL_ID, ON_PLATE, NAME, COUNT) VALUES (?, ?, ?, ?)");
                decoration.bind(1, id);
                decoration.bind(2, on_plate ? 1 : 0);
                decoration.bind(3, decoration_name);
                decoration.bind(4, count);
                run(std::move(decoration));
            }
        }
        for (const auto& [kind, names] : {std::pair<std::string, const std::vector<std::string>*>("desired", &content.get_desired_thresholds()),
                                          {"reached", &set.get_reached_thresholds()}}) {
            for (std::size_t position = 0; position < names->size(); position++) {
                common::sqlite_statement threshold = database.prepare("INSERT INTO GOAL_THRESHOLDS (GOAL_ID, KIND, POSITION, NAME) VALUES (?, ?, ?, ?)");
                threshold.bind(1, id);
                threshold.bind(2, kind);
                threshold.bind(3, static_cast<int>(position));
                threshold.bind(4, names->at(position));
                run(std::move(threshold));
            }
        }
        for (const named_row_way& way : content.get_choices().get_ways()) {
            write_goal_way(database, id, way);
        }
        for (const auto& [weapon_name, target] : content.get_choices().get_bowgun_targets()) {
            write_goal_bowgun_target(database, id, weapon_name, target);
        }
    });
    return id;
}

std::vector<user_data::goal_set> user_data::goal_records::load_goals() const {
    common::sqlite_statement query = database.prepare(
        "SELECT ID, SAVED_AT, NAME, BLADEMASTER, MALE, HELMET, PLATE, GAUNTLETS, WAIST, LEGGINGS, WEAPON_DECORATION_SLOTS, FREE_1_SLOTS, FREE_2_SLOTS, FREE_3_SLOTS, "
        "FREE_PLATE_SLOTS, WEAPON_NAME FROM GOALS ORDER BY SAVED_AT DESC, ID DESC");
    std::vector<goal_set> goals;
    while (query.step()) {
        const int id = query.column_int(0);
        std::array<std::vector<saved_set::decoration_count>, 2> decorations;
        // in the order they were saved
        common::sqlite_statement decoration_query = database.prepare("SELECT ON_PLATE, NAME, COUNT FROM GOAL_DECORATIONS WHERE GOAL_ID = ? ORDER BY rowid");
        decoration_query.bind(1, id);
        while (decoration_query.step()) {
            decorations.at(decoration_query.column_int(0) != 0 ? 1 : 0).emplace_back(decoration_query.column_text(1), decoration_query.column_int(2));
        }
        const auto thresholds = [this, id](const std::string& kind) {
            common::sqlite_statement threshold_query = database.prepare("SELECT NAME FROM GOAL_THRESHOLDS WHERE GOAL_ID = ? AND KIND = ? ORDER BY POSITION");
            threshold_query.bind(1, id);
            threshold_query.bind(2, kind);
            std::vector<std::string> names;
            while (threshold_query.step()) {
                names.push_back(threshold_query.column_text(0));
            }
            return names;
        };
        std::vector<named_row_way> ways;
        common::sqlite_statement way_query = database.prepare("SELECT ROW_KIND, ROW_NAME, START_KIND, VARIANT, START_INDEX FROM GOAL_WAYS WHERE GOAL_ID = ?");
        way_query.bind(1, id);
        while (way_query.step()) {
            const cost_row_kind kind = row_kind_of(way_query.column_text(0));
            const std::string row_name = way_query.column_text(1);
            if (kind == cost_row_kind::piece) {
                ways.emplace_back(kind, row_name, named_piece_way(start_kind_of(way_query.column_text(2)), way_query.column_int(3)));
            }
            else if (kind == cost_row_kind::decoration) {
                ways.emplace_back(kind, row_name, way_query.column_int(3));
            }
            else {
                std::vector<std::string> chain;
                common::sqlite_statement chain_query = database.prepare("SELECT NAME FROM GOAL_WAY_CHAINS WHERE GOAL_ID = ? AND ROW_NAME = ? ORDER BY POSITION");
                chain_query.bind(1, id);
                chain_query.bind(2, row_name);
                while (chain_query.step()) {
                    chain.push_back(chain_query.column_text(0));
                }
                ways.emplace_back(kind, row_name,
                                  named_weapon_path(std::move(chain), static_cast<std::size_t>(way_query.column_int(4)), start_kind_of(way_query.column_text(2))));
            }
        }
        std::map<std::string, data_structures::bowgun_state> targets;
        common::sqlite_statement target_query = database.prepare("SELECT WEAPON_NAME, STAGE, ATTACHMENTS FROM GOAL_BOWGUN_TARGETS WHERE GOAL_ID = ?");
        target_query.bind(1, id);
        while (target_query.step()) {
            targets.emplace(target_query.column_text(0), data_structures::bowgun_state(target_query.column_int(1), attachments_of(target_query.column_text(2))));
        }
        saved_set set({query.column_text(5), query.column_text(6), query.column_text(7), query.column_text(8), query.column_text(9)}, query.column_int(10),
                      std::move(decorations.at(0)), std::move(decorations.at(1)), query.column_int(11), query.column_int(12), query.column_int(13), query.column_int(14),
                      thresholds("reached"));
        goals.emplace_back(id, query.column_text(1), query.column_text(2),
                           goal_content(query.column_int(3) != 0, query.column_int(4) != 0, std::move(set), query.column_text(15), thresholds("desired"),
                                        named_choices(ways, std::move(targets))));
    }
    return goals;
}

void user_data::goal_records::rename_goal(const int id, const std::string& name) {
    common::sqlite_statement statement = database.prepare("UPDATE GOALS SET NAME = ? WHERE ID = ?");
    statement.bind(1, name);
    statement.bind(2, id);
    run(std::move(statement));
}

void user_data::goal_records::set_goal_weapon(const int id, const std::string& weapon_name) {
    common::sqlite_statement statement = database.prepare("UPDATE GOALS SET WEAPON_NAME = ? WHERE ID = ?");
    statement.bind(1, weapon_name);
    statement.bind(2, id);
    run(std::move(statement));
}

void user_data::goal_records::set_goal_way(const int id, const named_row_way& way) {
    in_transaction(database, [&] { write_goal_way(database, id, way); });
}

void user_data::goal_records::set_goal_bowgun_target(const int id, const std::string& weapon_name, const data_structures::bowgun_state& target) {
    in_transaction(database, [&] { write_goal_bowgun_target(database, id, weapon_name, target); });
}

void user_data::goal_records::remove_goal(const int id) {
    common::sqlite_statement statement = database.prepare("DELETE FROM GOALS WHERE ID = ?");
    statement.bind(1, id);
    run(std::move(statement));
}
