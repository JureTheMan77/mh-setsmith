//
// One weapon of the drawn weapon tree: its row from the top and its place in the row.
//

#ifndef MHFU_APP_WEAPON_TREE_NODE_H
#define MHFU_APP_WEAPON_TREE_NODE_H

namespace user_data {
    class weapon_tree_node {
    private:
        //// these fields cannot be changed
        int weapon_id;
        int level;
        int column;
        ////

    public:
        weapon_tree_node(const int weapon_id, const int level, const int column) : weapon_id(weapon_id), level(level), column(column) {
        }

        [[nodiscard]] int get_weapon_id() const {
            return weapon_id;
        }

        [[nodiscard]] int get_level() const {
            return level;
        }

        [[nodiscard]] int get_column() const {
            return column;
        }
    };
} // user_data

#endif //MHFU_APP_WEAPON_TREE_NODE_H
