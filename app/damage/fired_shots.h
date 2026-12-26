//
// The shots of a fight that are alike.
//

#ifndef MHFU_APP_FIRED_SHOTS_H
#define MHFU_APP_FIRED_SHOTS_H

#include <string>
#include <utility>

#include "damage_split.h"

namespace user_data {
    class fired_shots {
    private:
        //// these fields cannot be changed
        std::string name;
        int charge;
        double count;
        damage_split damage;
        ////

    public:
        fired_shots(std::string name, const int charge, const double count, const damage_split& damage) : name(std::move(name)), charge(charge), count(count), damage(damage) {
        }

        // the ammo or the coating, empty for a bow without a coating
        [[nodiscard]] const std::string& get_name() const {
            return name;
        }

        // of a bow, 0 is not charged
        [[nodiscard]] int get_charge() const {
            return charge;
        }

        // taken from what the hunter carries, not whole when the time runs out
        [[nodiscard]] double get_count() const {
            return count;
        }

        // of all of them
        [[nodiscard]] const damage_split& get_damage() const {
            return damage;
        }
    };
} // user_data

#endif //MHFU_APP_FIRED_SHOTS_H
