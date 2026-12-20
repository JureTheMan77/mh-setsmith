//
// A weapon in the equipment box of a hunter, once however many copies there are.
//

#ifndef MHFU_APP_OWNED_WEAPON_H
#define MHFU_APP_OWNED_WEAPON_H

#include <optional>
#include <string>
#include <utility>

#include "data_structures/bowgun_state.h"

namespace user_data {
    class owned_weapon {
    private:
        //// these fields cannot be changed
        bool ranged;
        std::string name;
        std::optional<data_structures::bowgun_state> bowgun; // of the copy at the highest stage, only for bowguns
        ////

    public:
        owned_weapon(const bool ranged, std::string name, std::optional<data_structures::bowgun_state> bowgun)
            : ranged(ranged), name(std::move(name)), bowgun(std::move(bowgun)) {
        }

        [[nodiscard]] bool is_ranged() const {
            return ranged;
        }

        [[nodiscard]] const std::string& get_name() const {
            return name;
        }

        [[nodiscard]] const std::optional<data_structures::bowgun_state>& get_bowgun() const {
            return bowgun;
        }
    };
} // user_data

#endif //MHFU_APP_OWNED_WEAPON_H
