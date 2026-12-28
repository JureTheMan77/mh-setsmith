#include "poison.h"

#include <algorithm>

#include "class_plan.h"
#include "status_counter.h"

namespace user_data {
    double poison_damage(const monster_poison& poison, const dose_rate& doses) {
        status_counter counter(poison.get_threshold(), poison.get_drain_frames(), poison.get_drain(), poison.get_growth(), poison.get_most_growths());
        const double kept = counter.kept_of(doses);
        if (kept <= 0 || poison.get_length() < 1) {
            return 0;
        }
        double damage = 0;
        for (double now = counter.get_left() / kept; now < fight_frames; now += counter.get_left() / kept) {
            const double frames = std::min(static_cast<double>(poison.get_length()), fight_frames - now);
            damage += poison.get_rate() * frames;
            now += frames;
            counter.empty();
            counter.give_below(kept * frames);
            counter.grow();
        }
        return damage;
    }
} // user_data
