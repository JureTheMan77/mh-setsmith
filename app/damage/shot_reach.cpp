#include "shot_reach.h"

#include <algorithm>
#include <cstddef>
#include <ranges>

namespace user_data {
    int reach_of_arrows(const attacker& bow, const int charge, const move_book& book) {
        // the strongest arrow is the slowest one
        const auto reach = [&](const arrow& one) { return one.get_flight().changed(1, book.get("bow.arrow_speed", charge), 1, book.get("bow.arrow_spread", charge)).get_reach(); };
        return std::ranges::min(book.get_shots().arrows_of(bow.get_shots().at(static_cast<std::size_t>(charge)).get_kind()) | std::views::transform(reach));
    }

    int reach_of_ammo(const attacker& bowgun, const ammo& one) {
        const bowgun_stats& gun = *bowgun.get_gun();
        return one.get_flight().changed(gun.get_shot_speed(), 0, gun.get_shot_reach(), gun.get_shot_spread()).get_reach();
    }

    std::vector<int> shot_reaches(const attacker& weapon, const move_book& book) {
        std::vector<int> out;
        if (weapon.get_gun()) {
            for (const loaded_ammo& one : weapon.get_gun()->get_ammo()) {
                out.push_back(reach_of_ammo(weapon, book.get_shots().ammo_of(one.get_ammo_id())));
            }
        }
        for (std::size_t charge = 0; charge < weapon.get_shots().size(); charge++) {
            out.push_back(reach_of_arrows(weapon, static_cast<int>(charge), book));
        }
        return out;
    }
} // user_data
