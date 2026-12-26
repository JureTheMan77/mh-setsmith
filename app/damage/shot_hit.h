//
// What an arrow or a bullet hits with.
//

#ifndef MHFU_APP_SHOT_HIT_H
#define MHFU_APP_SHOT_HIT_H

#include <optional>

#include "search_session/weapon_attribute.h"

namespace user_data {
    class shot_hit {
    private:
        //// these fields cannot be changed
        int power;
        double factor;
        bool critical_distance;
        double weapon_factor;
        std::optional<weapon_attribute> kind;
        int element;
        ////

    public:
        shot_hit(const int power, const double factor, const bool critical_distance, const double weapon_factor, const std::optional<weapon_attribute> kind, const int element)
            : power(power), factor(factor), critical_distance(critical_distance), weapon_factor(weapon_factor), kind(kind), element(element) {
        }

        // percent of the attack
        [[nodiscard]] int get_power() const {
            return power;
        }

        // the charge, the coating, rapid fire and the skill
        [[nodiscard]] double get_factor() const {
            return factor;
        }

        // whether it is shot from there
        [[nodiscard]] bool is_from_critical_distance() const {
            return critical_distance;
        }

        // of the whole hit but the element
        [[nodiscard]] double get_weapon_factor() const {
            return weapon_factor;
        }

        [[nodiscard]] std::optional<weapon_attribute> get_kind() const {
            return kind;
        }

        // as the shot carries it, 0 without one
        [[nodiscard]] int get_element() const {
            return element;
        }
    };
} // user_data

#endif //MHFU_APP_SHOT_HIT_H
