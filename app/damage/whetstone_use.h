//
// When a blade is sharpened in a fight.
//

#ifndef MHFU_APP_WHETSTONE_USE_H
#define MHFU_APP_WHETSTONE_USE_H

namespace user_data {
    class whetstone_use {
    private:
        //// these fields cannot be changed
        int level;
        int most;
        ////

    public:
        whetstone_use(const int level, const int most) : level(level), most(most) {
        }

        // of the bar when the blade is sharpened
        [[nodiscard]] int get_level() const {
            return level;
        }

        // how many times at most, then the blade gets blunt
        [[nodiscard]] int get_most() const {
            return most;
        }
    };
} // user_data

#endif //MHFU_APP_WHETSTONE_USE_H
