#include "weapon_choice.h"

#include <algorithm>

namespace user_data {
    std::vector<data_structures::weapon> swap_weapons(const data_structures::weapon_tree& weapons, const bool ranged, const int min_slots) {
        std::vector<data_structures::weapon> out;
        for (const data_structures::weapon& weapon : weapons.get_weapons()) {
            if (weapon.is_ranged() == ranged && weapon.get_decoration_slots() >= min_slots) {
                out.push_back(weapon);
            }
        }
        std::ranges::stable_sort(out, {}, &data_structures::weapon::get_name);
        return out;
    }

    std::optional<weapon_path> path_from(const data_structures::weapon_tree& weapons, const int weapon_id, const int start_id, const data_structures::step_kind start) {
        if (start == data_structures::step_kind::upgrade) {
            return std::nullopt;
        }
        if (start != data_structures::step_kind::owned && !std::ranges::contains(weapons.starts_of(start_id), start)) {
            return std::nullopt;
        }
        for (const std::vector<int>& chain : weapons.chains_to(weapon_id)) {
            const auto found = std::ranges::find(chain, start_id);
            if (found != chain.end()) {
                return weapon_path(chain, static_cast<std::size_t>(found - chain.begin()), start);
            }
        }
        return std::nullopt;
    }
} // user_data
