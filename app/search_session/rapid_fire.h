//
// How a Light Bowgun shoots one kind of ammo several times at once.
//

#ifndef MHFU_APP_RAPID_FIRE_H
#define MHFU_APP_RAPID_FIRE_H

namespace user_data {
    class rapid_fire {
    private:
        //// these fields cannot be changed
        int shots;
        double factor;
        int pace;
        ////

    public:
        rapid_fire(const int shots, const double factor, const int pace) : shots(shots), factor(factor), pace(pace) {
        }

        // for one from the clip
        [[nodiscard]] int get_shots() const {
            return shots;
        }

        // of the power of every one
        [[nodiscard]] double get_factor() const {
            return factor;
        }

        // 0 to 3, the moves rapid_* it plays
        [[nodiscard]] int get_pace() const {
            return pace;
        }
    };
} // user_data

#endif //MHFU_APP_RAPID_FIRE_H
