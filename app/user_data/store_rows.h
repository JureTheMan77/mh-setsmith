//
// What the kinds of records in the user's file share: transactions, bowgun attachments as text, the search conditions in rows.
//

#ifndef MHFU_APP_STORE_ROWS_H
#define MHFU_APP_STORE_ROWS_H

#include <array>
#include <cstddef>
#include <functional>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "common/sqlite_database.h"
#include "common/sqlite_statement.h"
#include "condition_group.h"
#include "data_structures/bowgun_state.h"
#include "search_conditions.h"

namespace user_data::store_rows {
    inline const std::string EXCLUDED_PIECE = "excluded_piece";
    inline const std::string EXCLUDED_DECORATION = "excluded_decoration";
    inline const std::string EXCLUDED_MATERIAL = "excluded_material";

    // keeps everything or nothing, a failed save leaves no half search behind
    void in_transaction(common::sqlite_database& database, std::function_ref<void()> work);
    void run(common::sqlite_statement statement);
    std::string attachments_text(const data_structures::bowgun_state& state);
    std::set<data_structures::bowgun_attachment> attachments_of(const std::string& text);
    // the columns BLADEMASTER to ONLY_REACHABLE, in that order from first on
    void bind_conditions(common::sqlite_statement& statement, int first, const user_data::search_conditions& conditions);
    // a row of the columns BLADEMASTER to ONLY_REACHABLE, the condition and the names of each kind
    user_data::search_conditions conditions_of_row(const common::sqlite_statement& row, user_data::condition_group condition,
                                                   std::function_ref<std::vector<std::string>(const std::string&)> names_of);
    std::array<std::pair<const std::string*, const std::vector<std::string>*>, 3> name_lists(const user_data::search_conditions& conditions);
    // the columns NODE, PARENT, POSITION, IS_GROUP, NAME, AT_LEAST, ENABLED of one node, bound by the caller from the given position on
    using node_writer = std::function_ref<void(int node, std::optional<int> parent, int position, bool is_group, const std::string& name, std::optional<std::size_t> at_least,
                                               bool enabled)>;
    // the group as node, its leaves and groups after it depth first, returns the next free node
    int write_group(node_writer write, const user_data::condition_group& group, int node, std::optional<int> parent, int position);
    void bind_node(common::sqlite_statement& statement, int first, int node, std::optional<int> parent, int position, bool is_group, const std::string& name,
                   std::optional<std::size_t> at_least, bool enabled);
    // row has the columns NODE, IS_GROUP, NAME, AT_LEAST, ENABLED of a group, children gives those of a node's children by POSITION
    user_data::condition_group group_of_row(const common::sqlite_statement& row, std::function_ref<common::sqlite_statement(int)> children);
    // top gives the row of the top node, nothing there is an empty condition
    user_data::condition_group read_tree(common::sqlite_statement top, std::function_ref<common::sqlite_statement(int)> children);
} // user_data::store_rows

#endif //MHFU_APP_STORE_ROWS_H
