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
        double thrift;
        ////

    public:
        whetstone_use(const int level, const int most, const double thrift = 1) : level(level), most(most), thrift(thrift) {
        }

        // of the bar when the blade is sharpened
        [[nodiscard]] int get_level() const {
            return level;
        }

        // how many times at most, then the blade gets blunt
        [[nodiscard]] int get_most() const {
            return most;
        }

        // From 0 to 1, how much the attacks spare the blade: 1 when every unit of the bar has to be brought back. What is left of it when the
        // time is up was spared for nothing.
        [[nodiscard]] double get_thrift() const {
            return thrift;
        }
    };
} // user_data

#endif //MHFU_APP_WHETSTONE_USE_H
