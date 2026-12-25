#include "store_rows.h"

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

namespace user_data::store_rows {
    // keeps everything or nothing, a failed save leaves no half search behind
    void in_transaction(common::sqlite_database& database, const std::function_ref<void()> work) {
        database.execute("BEGIN");
        try {
            work();
        }
        catch (...) {
            database.execute("ROLLBACK");
            throw;
        }
        database.execute("COMMIT");
    }

    void run(common::sqlite_statement statement) {
        while (statement.step()) {
        }
    }

    // the names OWNED_WEAPONS.ATTACHMENTS holds
    const std::array<std::pair<data_structures::bowgun_attachment, std::string>, 5> attachment_names = {{
        {data_structures::bowgun_attachment::silencer, "silencer"},
        {data_structures::bowgun_attachment::long_barrel, "long_barrel"},
        {data_structures::bowgun_attachment::power_barrel, "power_barrel"},
        {data_structures::bowgun_attachment::shield, "shield"},
        {data_structures::bowgun_attachment::zoom_scope, "zoom_scope"},
    }};

    std::string attachments_text(const data_structures::bowgun_state& state) {
        std::string out;
        for (const auto& [attachment, name] : attachment_names) {
            if (state.has(attachment)) {
                out += (out.empty() ? "" : ",") + name;
            }
        }
        return out;
    }

    std::set<data_structures::bowgun_attachment> attachments_of(const std::string& text) {
        std::set<data_structures::bowgun_attachment> out;
        std::size_t start = 0;
        while (start < text.size()) {
            const std::size_t comma = std::min(text.find(',', start), text.size());
            const std::string name = text.substr(start, comma - start);
            const auto found = std::ranges::find(attachment_names, name, &std::pair<data_structures::bowgun_attachment, std::string>::second);
            if (found == attachment_names.end()) {
                throw std::runtime_error("The user data names an unknown bowgun attachment: " + name);
            }
            out.insert(found->first);
            start = comma + 1;
        }
        return out;
    }

    // the columns BLADEMASTER to ONLY_REACHABLE, in that order from first on
    void bind_conditions(common::sqlite_statement& statement, const int first, const user_data::search_conditions& conditions) {
        statement.bind(first, conditions.is_blademaster() ? 1 : 0);
        statement.bind(first + 1, conditions.is_male() ? 1 : 0);
        statement.bind(first + 2, conditions.get_weapon_decoration_slots());
        statement.bind(first + 3, conditions.get_weapon_name());
        statement.bind(first + 4, conditions.get_excluded().get_min_rarity());
        statement.bind(first + 5, conditions.get_excluded().get_max_rarity());
        statement.bind(first + 6, conditions.get_max_negative_thresholds());
        statement.bind(first + 7, static_cast<int>(conditions.get_max_solutions()));
        statement.bind(first + 8, conditions.is_only_reachable() ? 1 : 0);
    }

    // a row of the columns BLADEMASTER to ONLY_REACHABLE, the condition and the names of each kind
    user_data::search_conditions conditions_of_row(const common::sqlite_statement& row, user_data::condition_group condition,
                                                   const std::function_ref<std::vector<std::string>(const std::string&)> names_of) {
        return user_data::search_conditions(
            std::move(condition), row.column_int(0) != 0, row.column_int(1) != 0, row.column_int(2), row.column_text(3),
            data_structures::exclusions(names_of(EXCLUDED_PIECE), names_of(EXCLUDED_DECORATION), names_of(EXCLUDED_MATERIAL), row.column_int(4), row.column_int(5)),
            row.column_int(6), static_cast<std::uint32_t>(row.column_int(7))
        ).with_only_reachable(row.column_int(8) != 0);
    }

    std::array<std::pair<const std::string*, const std::vector<std::string>*>, 3> name_lists(const user_data::search_conditions& conditions) {
        return {{
            {&EXCLUDED_PIECE, &conditions.get_excluded().get_piece_names()},
            {&EXCLUDED_DECORATION, &conditions.get_excluded().get_decoration_names()},
            {&EXCLUDED_MATERIAL, &conditions.get_excluded().get_material_names()},
        }};
    }

    // the group as node, its leaves and groups after it depth first, returns the next free node
    int write_group(const node_writer write, const user_data::condition_group& group, const int node, const std::optional<int> parent, const int position) {
        write(node, parent, position, true, group.get_name(), group.get_at_least(), group.is_enabled());
        int next = node + 1;
        int child_position = 0;
        for (const user_data::condition_leaf& leaf : group.get_leaves()) {
            write(next++, node, child_position++, false, leaf.get_name(), std::nullopt, leaf.is_enabled());
        }
        for (const user_data::condition_group& sub : group.get_groups()) {
            next = write_group(write, sub, next, node, child_position++);
        }
        return next;
    }

    void bind_node(common::sqlite_statement& statement, const int first, const int node, const std::optional<int> parent, const int position, const bool is_group,
                   const std::string& name, const std::optional<std::size_t> at_least, const bool enabled) {
        statement.bind(first, node);
        if (parent.has_value()) {
            statement.bind(first + 1, parent.value());
        }
        else {
            statement.bind_null(first + 1);
        }
        statement.bind(first + 2, position);
        statement.bind(first + 3, is_group ? 1 : 0);
        statement.bind(first + 4, name);
        if (at_least.has_value()) {
            statement.bind(first + 5, static_cast<int>(at_least.value()));
        }
        else {
            statement.bind_null(first + 5);
        }
        statement.bind(first + 6, enabled ? 1 : 0);
    }

    // row has the columns NODE, IS_GROUP, NAME, AT_LEAST, ENABLED of a group, children gives those of a node's children by POSITION
    user_data::condition_group group_of_row(const common::sqlite_statement& row, const std::function_ref<common::sqlite_statement(int)> children) {
        std::vector<user_data::condition_leaf> leaves;
        std::vector<user_data::condition_group> groups;
        common::sqlite_statement child = children(row.column_int(0));
        while (child.step()) {
            if (child.column_int(1) != 0) {
                groups.push_back(group_of_row(child, children));
            }
            else {
                leaves.emplace_back(child.column_text(2), child.column_int(4) != 0);
            }
        }
        const std::optional<std::size_t> at_least = row.column_is_null(3) ? std::nullopt : std::optional<std::size_t>(row.column_int(3));
        return {row.column_text(2), at_least, row.column_int(4) != 0, std::move(leaves), std::move(groups)};
    }

    // top gives the row of the top node, nothing there is an empty condition
    user_data::condition_group read_tree(common::sqlite_statement top, const std::function_ref<common::sqlite_statement(int)> children) {
        return top.step() ? group_of_row(top, children) : user_data::condition_group::all_of({});
    }
} // user_data::store_rows
