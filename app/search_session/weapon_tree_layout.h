//
// The chains to a weapon laid out as a tree: the roots on top, the weapon below them, what it becomes at the bottom.
//

#ifndef MHFU_APP_WEAPON_TREE_LAYOUT_H
#define MHFU_APP_WEAPON_TREE_LAYOUT_H

#include <functional>
#include <utility>
#include <vector>

#include "weapon_tree_node.h"

namespace user_data {
    class weapon_tree_layout {
    private:
        //// these fields cannot be changed
        std::vector<weapon_tree_node> nodes; // by level, in a level by column
        std::vector<std::pair<int, int>> edges; // from a weapon to the one it upgrades into, in the order they first appear
        int levels;
        int widest;
        int target_level;
        ////

    public:
        weapon_tree_layout(std::vector<weapon_tree_node> nodes, std::vector<std::pair<int, int>> edges, int levels, int widest, int target_level);

        [[nodiscard]] const std::vector<weapon_tree_node>& get_nodes() const {
            return nodes;
        }

        [[nodiscard]] const std::vector<std::pair<int, int>>& get_edges() const {
            return edges;
        }

        [[nodiscard]] int get_levels() const {
            return levels;
        }

        // the most nodes in one level
        [[nodiscard]] int get_widest() const {
            return widest;
        }

        // where the weapon the tree is of stands, alone
        [[nodiscard]] int get_target_level() const {
            return target_level;
        }

        // nothing for a weapon outside the tree
        [[nodiscard]] const weapon_tree_node* find(int weapon_id) const;
    };

    // chains as weapon_tree::chains_to gives them, each from a root to the same weapon; a weapon sits by its longest distance to that weapon
    [[nodiscard]] weapon_tree_layout layout_chains(const std::vector<std::vector<int>>& chains);

    // the same with everything the weapon becomes below it, by the longest distance; next gives the direct upgrades of a weapon
    // an upgrade back into a weapon above keeps its edge, the only kind that goes up; what else that weapon becomes counts from the target
    [[nodiscard]] weapon_tree_layout layout_around(const std::vector<std::vector<int>>& chains, std::function_ref<const std::vector<int>&(int)> next);
} // user_data

#endif //MHFU_APP_WEAPON_TREE_LAYOUT_H
