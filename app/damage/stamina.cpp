#include "stamina.h"

#include <string_view>

#include "threshold_ids.h"

namespace user_data {
    int stamina_of_dodge(const attacker& weapon, const move_book& book) {
        const int full = static_cast<int>(book.get("stamina.dodge"));
        const auto times = [&](const std::string_view name) { return static_cast<int>(full * static_cast<float>(book.get(name))); };
        if (weapon.has(threshold_ids::constitution_2)) {
            return full >> 1;
        }
        if (weapon.has(threshold_ids::constitution_1)) {
            return full - (full >> 2);
        }
        if (weapon.has(threshold_ids::constitution_minus_1)) {
            return times("stamina.constitution_1");
        }
        return weapon.has(threshold_ids::constitution_minus_2) ? times("stamina.constitution_2") : full;
    }

    double drained_stamina(const attacker& weapon, const double each_frame, const move_book& book) {
        double out = each_frame;
        if (weapon.has(threshold_ids::runner)) {
            // the frames with a bit of the mask are spared
            out /= book.get("stamina.runner_mask") + 1;
        }
        if (weapon.has(threshold_ids::flat_footed)) {
            out *= 1 + 1 / book.get("stamina.flat_footed_every");
        }
        return out;
    }
} // user_data
