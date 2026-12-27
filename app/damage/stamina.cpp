#include "stamina.h"

#include "threshold_ids.h"

namespace user_data {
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
