#include "blade_poison.h"

#include <algorithm>

#include "blade_rates.h"

namespace user_data {
    std::vector<poison_dose> blade_doses(const attacker& weapon, const std::vector<hit_run>& runs) {
        constexpr double noise = 1e-9;
        const std::vector<attribute_value>& attributes = weapon.get_attributes();
        const auto poison = std::ranges::find(attributes, weapon_attribute::poison, &attribute_value::get_kind);
        std::vector<poison_dose> out;
        if (poison == attributes.end()) {
            return out;
        }
        const double hits_each = hits_of_dose(weapon);
        double missing = hits_each;
        for (const hit_run& run : runs) {
            double landed = 0;
            while (run.get_hits() - landed >= missing - noise) {
                landed += missing;
                out.emplace_back(run.get_from() + run.get_frames() * landed / run.get_hits(), poison->get_value());
                missing = hits_each;
            }
            missing -= run.get_hits() - landed;
        }
        return out;
    }
} // user_data
