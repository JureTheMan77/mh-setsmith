#include "diagram_layout.h"

#include <algorithm>
#include <cstddef>

namespace {
    // the places of the children of group from first_row on, returns how many rows they take
    int place_children(const user_data::condition_group& group, user_data::group_path& path, const int column, const int first_row, std::vector<diagram_place>& out) {
        int row = first_row;
        for (std::size_t leaf = 0; leaf < group.get_leaves().size(); leaf++) {
            out.emplace_back(diagram_place::kind::leaf, path, leaf, column, row++);
        }
        for (std::size_t index = 0; index < group.get_groups().size(); index++) {
            path.push_back(index);
            // the group stands in the middle row of its children, an empty one takes a row
            const std::size_t at = out.size();
            out.emplace_back(diagram_place::kind::group, path, 0, column, row);
            const int span = std::max(1, place_children(group.get_groups().at(index), path, column + 1, row, out));
            out.at(at) = diagram_place(diagram_place::kind::group, path, 0, column, row + (span - 1) / 2);
            row += span;
            path.pop_back();
        }
        return row - first_row;
    }
}

std::vector<diagram_place> layout_of(const user_data::condition_group& tree) {
    std::vector<diagram_place> out;
    user_data::group_path path;
    out.emplace_back(diagram_place::kind::group, path, 0, 0, 0);
    const int rows = place_children(tree, path, 1, 0, out);
    out.emplace_back(diagram_place::kind::add_group, path, 0, 1, rows);
    return out;
}
