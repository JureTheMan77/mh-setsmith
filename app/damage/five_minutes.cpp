#include "five_minutes.h"

#include <cstddef>
#include <optional>
#include <stdexcept>
#include <utility>

#include "blade_minutes.h"
#include "bow_shots.h"
#include "bowgun_shots.h"

namespace user_data {
    damage_result five_minutes(const attacker& weapon, const target& monster, const move_book& book) {
        const bool bow = weapon.get_class() == data_structures::weapon_class::bow;
        if (!bow && !data_structures::is_bowgun(weapon.get_class())) {
            return blade_minutes(weapon, monster, book);
        }
        std::optional<damage_result> best;
        for (std::size_t part = 0; part < monster.get_parts().size(); part++) {
            std::optional<damage_result> one = bow ? bow_shots(weapon, monster, part, book) : bowgun_shots(weapon, monster, part, book);
            if (one && (!best || one->get_damage().get_total() > best->get_damage().get_total())) {
                best = std::move(one);
            }
        }
        if (!best) {
            throw std::invalid_argument("a monster no shot hits");
        }
        return *best;
    }
} // user_data
