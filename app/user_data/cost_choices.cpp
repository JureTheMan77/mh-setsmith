#include "cost_choices.h"

namespace user_data {
    cost_choices cost_choices::with_way(const cost_row_kind kind, const int id, cost_way way) const {
        cost_choices out = *this;
        out.ways.insert_or_assign({kind, id}, std::move(way));
        return out;
    }

    std::optional<cost_way> cost_choices::find(const cost_row_kind kind, const int id) const {
        const auto found = ways.find({kind, id});
        if (found == ways.end()) {
            return std::nullopt;
        }
        return found->second;
    }

    cost_choices cost_choices::with_bowgun_target(const int weapon_id, data_structures::bowgun_state target) const {
        cost_choices out = *this;
        out.bowgun_targets.insert_or_assign(weapon_id, std::move(target));
        return out;
    }

    std::optional<data_structures::bowgun_state> cost_choices::find_bowgun_target(const int weapon_id) const {
        const auto found = bowgun_targets.find(weapon_id);
        if (found == bowgun_targets.end()) {
            return std::nullopt;
        }
        return found->second;
    }

    cost_choices cost_choices::without_weapon(const int weapon_id) const {
        cost_choices out = *this;
        out.ways.erase({cost_row_kind::weapon, weapon_id});
        out.bowgun_targets.erase(weapon_id);
        return out;
    }
} // user_data
