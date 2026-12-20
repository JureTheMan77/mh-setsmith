//
// Where one node of the condition diagram stands: its column is the depth, its row the line it takes
//

#ifndef SETSMITH_DIAGRAM_PLACE_H
#define SETSMITH_DIAGRAM_PLACE_H

#include <cstddef>
#include <utility>

#include "user_data/condition_tree.h"

class diagram_place {
public:
    enum class kind { group, leaf, add_group };

private:
    kind what;
    // the group, or the group of the leaf
    user_data::group_path path;
    // the index among the leaves of the group, 0 for the others
    std::size_t leaf;
    int column;
    int row;

public:
    diagram_place(const kind what, user_data::group_path path, const std::size_t leaf, const int column, const int row)
        : what(what), path(std::move(path)), leaf(leaf), column(column), row(row) {
    }

    [[nodiscard]] kind get_kind() const {
        return what;
    }

    [[nodiscard]] const user_data::group_path& get_path() const {
        return path;
    }

    [[nodiscard]] std::size_t get_leaf() const {
        return leaf;
    }

    [[nodiscard]] int get_column() const {
        return column;
    }

    [[nodiscard]] int get_row() const {
        return row;
    }

    [[nodiscard]] bool operator==(const diagram_place& other) const = default;
};

#endif //SETSMITH_DIAGRAM_PLACE_H
