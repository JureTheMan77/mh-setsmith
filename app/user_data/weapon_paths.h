//
// Every way to a weapon the cost on a card offers, in the order that settles a tie of price.
//

#ifndef MHFU_APP_WEAPON_PATHS_H
#define MHFU_APP_WEAPON_PATHS_H

#include <optional>
#include <string>
#include <vector>

#include "data_structures/weapon_tree.h"
#include "user_data/owned_list.h"
#include "weapon_path.h"

namespace user_data {
    // have, forge, ticket or Felyne; an upgrade starts no way and throws
    [[nodiscard]] std::string start_kind_text(data_structures::step_kind kind);

    // as start_kind_text, a draw with its stone and chance
    [[nodiscard]] std::string start_text(const data_structures::weapon_tree& weapons, int weapon_id, data_structures::step_kind kind);
    // weapons are ordered by id, an unknown id throws
    [[nodiscard]] const data_structures::weapon& weapon_by_id(const data_structures::weapon_tree& weapons, int weapon_id);

    // the hunter's copy of the weapon, matched by ranged and name
    [[nodiscard]] std::optional<owned_weapon> owned_copy(const owned_list& owned, const data_structures::weapon& weapon);

    // chains as chains_to gives them, on each from the weapon towards the root, at one weapon have, forge, ticket, Felyne
    // a path that is the same as an earlier one from its start on is left out
    [[nodiscard]] std::vector<weapon_path> weapon_paths(const data_structures::weapon_tree& weapons, int weapon_id, const owned_list& owned);

    // "from Bone Blade, forge, 8 steps", the steps are the upgrades after the start
    [[nodiscard]] std::string weapon_path_label(const data_structures::weapon_tree& weapons, const weapon_path& path);
} // user_data

#endif //MHFU_APP_WEAPON_PATHS_H
