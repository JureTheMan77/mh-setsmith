//
// What a Gunlance shoots.
//

#ifndef MHFU_APP_WEAPON_SHELLS_H
#define MHFU_APP_WEAPON_SHELLS_H

namespace user_data {
    class weapon_shells {
    private:
        //// these fields cannot be changed
        int kind;
        int level;
        int power;
        int fire;
        int wyvern_power;
        int wyvern_fire;
        ////

    public:
        weapon_shells(const int kind, const int level, const int power, const int fire, const int wyvern_power, const int wyvern_fire)
            : kind(kind), level(level), power(power), fire(fire), wyvern_power(wyvern_power), wyvern_fire(wyvern_fire) {
        }

        // 0 Normal, 1 Wide, 2 Long
        [[nodiscard]] int get_kind() const {
            return kind;
        }

        // 1 to 5
        [[nodiscard]] int get_level() const {
            return level;
        }

        // the same on every part
        [[nodiscard]] int get_power() const {
            return power;
        }

        [[nodiscard]] int get_fire() const {
            return fire;
        }

        // of every hit of Wyvern's Fire
        [[nodiscard]] int get_wyvern_power() const {
            return wyvern_power;
        }

        [[nodiscard]] int get_wyvern_fire() const {
            return wyvern_fire;
        }
    };
} // user_data

#endif //MHFU_APP_WEAPON_SHELLS_H
