#include "poison.h"

#include <algorithm>

#include "class_plan.h"
#include "status_counter.h"

namespace user_data {
    namespace {
        // part_of is what of a poisoning still counts, by the frames that are left, those until it begins and its length
        double all_poisonings(const monster_poison& poison, const dose_rate& doses, const auto& part_of) {
            status_counter counter(poison.get_threshold(), poison.get_drain_frames(), poison.get_drain(), poison.get_growth(), poison.get_most_growths());
            const double kept = counter.kept_of(doses);
            if (kept <= 0 || poison.get_length() < 1) {
                return 0;
            }
            const double length = poison.get_length();
            double damage = 0;
            for (double now = 0; now < fight_frames;) {
                const double wait = counter.get_left() / kept;
                damage += poison.get_rate() * length * part_of(fight_frames - now, wait, length);
                now += wait + length;
                counter.empty();
                counter.give_below(kept * length);
                counter.grow();
            }
            return damage;
        }
    }

    double poison_damage(const monster_poison& poison, const dose_rate& doses) {
        return all_poisonings(poison, doses, [](const double left, const double wait, const double length) { return std::clamp((left - wait) / length, 0.0, 1.0); });
    }

    double even_poison(const monster_poison& poison, const dose_rate& doses) {
        return all_poisonings(poison, doses, [](const double left, const double wait, const double length) { return std::min(left / (wait + length), 1.0); });
    }
} // user_data
