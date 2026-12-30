#include "shot_reach.h"

#include <algorithm>
#include <cstddef>
#include <ranges>

#include "shot_flight.h"

namespace user_data {
    int reach_of_arrows(const attacker& bow, const int charge, const move_book& book) {
        // the strongest arrow is the slowest one
        const auto reach = [&](const arrow& one) { return reach_of(arrow_flight(one, charge, bow.get_deviation(), book)); };
        return std::ranges::min(book.get_shots().arrows_of(bow.get_shots().at(static_cast<std::size_t>(charge)).get_kind()) | std::views::transform(reach));
    }

    int reach_of_ammo(const attacker& bowgun, const ammo& one) {
        return reach_of(ammo_flight(one, *bowgun.get_gun()));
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
