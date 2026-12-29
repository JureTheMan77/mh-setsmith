//
// A monster, the rank of the quest it is hunted in and how it is fought.
//

#ifndef MHFU_APP_HUNTED_MONSTER_H
#define MHFU_APP_HUNTED_MONSTER_H

#include <compare>
#include <optional>
#include <string>
#include <utility>

#include "damage/hunt_rank.h"

namespace user_data {
    class hunted_monster {
    private:
        //// these fields cannot be changed
        std::optional<std::string> name;
        hunt_rank rank = hunt_rank::g;
        bool close_coating = false;
        bool attacks = true;
        ////

    public:
        hunted_monster() = default;

        // the rank stays for the next monster when there is none, or when this one is not hunted in it
        hunted_monster(std::optional<std::string> name, const hunt_rank rank, const bool close_coating = false, const bool attacks = true)
            : name(std::move(name)), rank(rank), close_coating(close_coating), attacks(attacks) {
        }

        [[nodiscard]] const std::optional<std::string>& get_name() const {
            return name;
        }

        [[nodiscard]] hunt_rank get_rank() const {
            return rank;
        }

        // whether a bow uses Close Range Coating
        [[nodiscard]] bool uses_close_coating() const {
            return close_coating;
        }

        // whether the hunter spends time on the attacks of the monster
        [[nodiscard]] bool has_attacks() const {
            return attacks;
        }

        [[nodiscard]] auto operator<=>(const hunted_monster&) const = default;
    };
} // user_data

#endif //MHFU_APP_HUNTED_MONSTER_H
