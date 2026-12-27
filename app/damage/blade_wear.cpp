#include "blade_wear.h"

#include <algorithm>
#include <cmath>
#include <string_view>

#include "threshold_ids.h"

namespace user_data {
    namespace {
        int units_of(const move_book& book, const std::string_view name) {
            return static_cast<int>(std::abs(book.get(name)));
        }
    }

    int worn(const attacker& weapon, const int amount) {
        if (weapon.has(threshold_ids::sharp_sword)) {
            return std::max(amount / 2, 1);
        }
        return weapon.has(threshold_ids::blunt) ? 2 * amount : amount;
    }

    // Sharp Sword also spares every other hit, but not on a part too hard for the blade
    double wear_of_hit(const attacker& weapon, const double effect, const move_book& book) {
        if (effect <= book.get("hit.bounce")) {
            return worn(weapon, units_of(book, "sharpness.bounce"));
        }
        return worn(weapon, units_of(book, "sharpness.hit")) * (weapon.has(threshold_ids::sharp_sword) ? 0.5 : 1);
    }

    int restored_by_whetstone(const attacker& weapon, const move_book& book) {
        return units_of(book, "sharpen.restored") / (weapon.has(threshold_ids::weak_sharpening) ? 2 : 1);
    }
} // user_data
