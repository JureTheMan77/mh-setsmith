//
// every weapon with its upgrades and materials, and the cost of a path to one of them
//

#ifndef MHFU_SET_SEARCH_WEAPON_TREE_H
#define MHFU_SET_SEARCH_WEAPON_TREE_H
#include <cstddef>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "material_amount.h"
#include "step_kind.h"
#include "weapon.h"
#include "weapon_cost.h"
#include "weapon_draw.h"

namespace data_structures {
    class weapon_tree {
    private:
        //// these fields cannot be changed
        // ordered by id
        std::vector<weapon> weapons;
        std::map<int, std::size_t> index_by_id;
        // child to its parents, ordered by id
        std::map<int, std::vector<int>> parents;
        std::map<std::pair<int, step_kind>, std::vector<material_amount>> materials;
        std::set<int> felyne_weapons;
        std::map<int, weapon_draw> draws; // by weapon id
        ////

        [[nodiscard]] const weapon& weapon_of(int weapon_id) const;
        [[nodiscard]] bool upgrades_into(int from_id, int to_id) const;
        [[nodiscard]] std::optional<const std::vector<material_amount>&> materials_of(int weapon_id, step_kind kind) const;
        // chains that do not pass through a weapon already on the path, the game has upgrades in both directions
        [[nodiscard]] std::vector<std::vector<int>> chains_avoiding(int weapon_id, std::vector<int>& on_path) const;

    public:
        weapon_tree(std::vector<weapon> weapons, const std::vector<std::pair<int, int>>& upgrades, std::map<std::pair<int, step_kind>, std::vector<material_amount>> materials,
                    std::set<int> felyne_weapons, const std::vector<weapon_draw>& draws = {});

        [[nodiscard]] const std::vector<weapon>& get_weapons() const {
            return weapons;
        }

        [[nodiscard]] bool has_weapon(int weapon_id) const;

        // the name is compared without regard to case
        [[nodiscard]] std::optional<weapon> find(const std::string& name) const;

        // every chain from a weapon without parents to this one, each from the root to the weapon
        [[nodiscard]] std::vector<std::vector<int>> chains_to(int weapon_id) const;

        // the draw that can give the weapon
        [[nodiscard]] std::optional<weapon_draw> draw_of(int weapon_id) const;

        // what the stone can give, the rarest first; empty for any other item
        [[nodiscard]] std::vector<weapon_draw> draws_from(int item_id) const;

        // forge, ticket, felyne and draw as far as the weapon can be obtained that way, in this order
        [[nodiscard]] std::vector<step_kind> starts_of(int weapon_id) const;

        // the start is obtained the given way, every later weapon is an upgrade of the one before it
        [[nodiscard]] weapon_cost cost(const std::vector<int>& chain, std::size_t start_index, step_kind start) const;
    };
} // data_structures

#endif //MHFU_SET_SEARCH_WEAPON_TREE_H
