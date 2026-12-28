#include "blade_rates.h"

#include <cstddef>
#include <optional>

namespace user_data {
    namespace {
        // nothing for an element
        dose_rate* place_of(option_rates& rates, const weapon_attribute kind) {
            switch (kind) {
                case weapon_attribute::poison: return &rates.poison;
                case weapon_attribute::paralysis: return &rates.doses.at(static_cast<std::size_t>(status_kind::paralysis));
                case weapon_attribute::sleep: return &rates.doses.at(static_cast<std::size_t>(status_kind::sleep));
                default: return nullptr;
            }
        }
    }

    double hits_of_dose(const attacker& weapon) {
        return 3.0 * static_cast<double>(weapon.get_attributes().size()); // 0x09B635C0
    }

    option_rates blade_rates(const attacker& weapon, const damage_split& damage, const double hits, const double stun, const double frames) {
        option_rates out = {damage.get_raw() / frames, damage.get_other() / frames, damage.get_total() / frames};
        if (hits <= 0) {
            return out;
        }
        out.doses.at(static_cast<std::size_t>(status_kind::stun)) = {stun / frames, frames / hits};
        for (const attribute_value& one : weapon.get_attributes()) {
            if (dose_rate* place = place_of(out, one.get_kind())) {
                const double doses = hits / hits_of_dose(weapon);
                *place = {one.get_value() * doses / frames, frames / doses};
            }
        }
        return out;
    }
} // user_data
