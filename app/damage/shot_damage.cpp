#include "shot_damage.h"

#include <algorithm>
#include <array>
#include <cstdlib>

#include "low_health.h"
#include "threshold_ids.h"

namespace user_data {
    namespace {
        constexpr int strongest = 255; // the game keeps the power in a byte

        // counted in floats and cut to a whole number, a shot that hits is never nothing
        int power_of(const float value) {
            return std::clamp(static_cast<int>(value), 1, strongest);
        }

        int raw_damage(const attacker& weapon, const target_part& part, const shot_hit& one, const float critical, const move_book& book) {
            const float attack = static_cast<float>(attack_in_fight(weapon)) / 100.0F;
            int power = power_of(static_cast<float>(one.get_power()) * (attack * static_cast<float>(one.get_factor()) * critical));
            if (one.is_from_critical_distance()) {
                power = power_of(static_cast<float>(power) * static_cast<float>(book.get("shot.critical_distance")));
            }
            return std::max(1, static_cast<int>(static_cast<float>(one.get_weapon_factor()) * static_cast<float>(power) * (static_cast<float>(part.get_shot()) / 100.0F)));
        }
    }

    damage_split shot_damage(const attacker& weapon, const target_part& part, const shot_hit& one, const damage_source source, const move_book& book) {
        const double chance = std::min(std::abs(weapon.get_affinity()), 100) / 100.0;
        const int plain = raw_damage(weapon, part, one, 1, book);
        const int critical = raw_damage(weapon, part, one, static_cast<float>(book.get(weapon.get_affinity() > 0 ? "critical.better" : "critical.worse")), book);
        damage_split out;
        out.add(source, plain);
        out.add(damage_source::critical_hits, chance * (critical - plain));
        if (one.get_kind()) {
            out.add(damage_source::element, static_cast<int>(static_cast<float>(one.get_element()) * (static_cast<float>(part.get_element(*one.get_kind())) / 100.0F)));
        }
        return out;
    }

    damage_split average_damage(const attacker& weapon, const target& monster, const shot_hit& one, const damage_source source, const move_book& book) {
        damage_split out;
        for (const target_part& part : monster.get_parts()) {
            out.add(shot_damage(weapon, part, one, source, book), 1.0 / static_cast<double>(monster.get_parts().size()));
        }
        return out;
    }

    damage_split shot_damage(const attacker& weapon, const target& monster, const std::size_t part, const shot_hit& one, const int hits, const damage_source source, const move_book& book) {
        damage_split out = shot_damage(weapon, monster.get_parts().at(part), one, source, book);
        if (hits > 1) {
            out.add(average_damage(weapon, monster, one, source, book), hits - 1);
        }
        return out;
    }

    double shot_skill(const attacker& weapon, const int kind, const move_book& book) {
        constexpr std::array skills = {threshold_ids::normal_up, threshold_ids::pellet_up, threshold_ids::pierce_up};
        const bool raised = weapon.has(skills.at(static_cast<std::size_t>(kind))) || weapon.has(threshold_ids::every_shot_up);
        return raised ? book.get("shot.skill", kind) : 1;
    }
} // user_data
