#include "hit.h"

#include <algorithm>
#include <cstdlib>

#include "low_health.h"
#include "threshold_ids.h"

namespace user_data {
    namespace {
        constexpr int blue = 4;

        // the game counts in floats and cuts every step to a whole number
        int cut(const float value) {
            return static_cast<int>(value);
        }

        float percent(const int value) {
            return static_cast<float>(value) / 100.0F;
        }

        // how much of the attack reaches the part, without the blade
        float share_of(const attacker& weapon, const target_part& part, const swing& one, const move_book& book) {
            const class_factor& factor = book.factor_of(weapon.get_class());
            return std::max(percent(factor.get_cut()) * percent(one.get_factor()) * percent(part.get_cut()), percent(factor.get_impact()) * percent(part.get_impact()));
        }

        int raw_damage(const attacker& weapon, const swing& one, const float critical, const float effect) {
            int power = cut(static_cast<float>(one.get_power()) * critical);
            power = cut(static_cast<float>(power) * static_cast<float>(one.get_boost()));
            return std::max(1, cut(percent(attack_in_fight(weapon)) * static_cast<float>(power) * effect));
        }

        // every other hit is of the other sword
        double element_damage(const attacker& weapon, const target_part& part, const swing& one, const int colour, const move_book& book) {
            if (weapon.get_attributes().empty()) {
                return 0;
            }
            int sum = 0;
            for (const attribute_value& stored : weapon.get_attributes()) {
                int element = is_status(stored.get_kind()) ? 0 : stored.get_value();
                for (int times = 0; times < one.get_element_cuts(); times++) {
                    element = cut(static_cast<float>(element) * static_cast<float>(book.get("dual_blades.element")));
                }
                sum += cut(static_cast<float>(element) * static_cast<float>(book.get("sharpness.element", colour)) * percent(part.get_element(stored.get_kind())));
            }
            return static_cast<double>(sum) / static_cast<double>(weapon.get_attributes().size());
        }
    }

    int affinity_from_colour(const int colour, const int affinity) {
        return affinity <= 0 || colour < blue ? 0 : colour == blue ? 5 : 10;
    }

    double effect_of(const attacker& weapon, const target_part& part, const swing& one, const int colour, const move_book& book) {
        const float timing = one.is_well_timed() ? 1.0F : static_cast<float>(book.get("sharpness.badly_timed", colour));
        return timing * static_cast<float>(book.get("sharpness.attack", colour)) * share_of(weapon, part, one, book);
    }

    bool bounces(const attacker& weapon, const double effect, const move_book& book) {
        return effect <= book.get("hit.bounce") && !weapon.has(threshold_ids::esp);
    }

    damage_split hit_damage(const attacker& weapon, const target_part& part, const swing& one, const int colour, const move_book& book) {
        const float effect = static_cast<float>(effect_of(weapon, part, one, colour, book));
        const int affinity = std::clamp(weapon.get_affinity() + affinity_from_colour(colour, weapon.get_affinity()), -100, 100);
        // red has no critical hits
        const double chance = one.is_always_critical() ? 1 : colour == 0 ? 0 : std::abs(affinity) / 100.0;
        const bool better = one.is_always_critical() || affinity > 0;
        const int plain = raw_damage(weapon, one, 1, effect);
        const int critical = raw_damage(weapon, one, static_cast<float>(book.get(better ? "critical.better" : "critical.worse")), effect);
        const int bare = raw_damage(weapon, one, 1, share_of(weapon, part, one, book));
        damage_split out;
        out.add(damage_source::attack, bare);
        out.add(damage_source::sharpness, plain - bare);
        out.add(damage_source::critical_hits, chance * (critical - plain));
        out.add_other(damage_source::element, element_damage(weapon, part, one, colour, book));
        return out;
    }
} // user_data
