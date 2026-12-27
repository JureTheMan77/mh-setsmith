//
// One hit of a blade as it lands.
//

#ifndef MHFU_APP_SWING_H
#define MHFU_APP_SWING_H

namespace user_data {
    class swing {
    private:
        //// these fields cannot be changed
        int power;
        int factor;
        double boost;
        int element_cuts;
        bool critical;
        bool well_timed;
        ////

    public:
        explicit swing(const int power, const int factor = 100, const double boost = 1, const int element_cuts = 0, const bool critical = false, const bool well_timed = true)
            : power(power), factor(factor), boost(boost), element_cuts(element_cuts), critical(critical), well_timed(well_timed) {
        }

        // in percent of the attack
        [[nodiscard]] int get_power() const {
            return power;
        }

        // of the sharpness in percent
        [[nodiscard]] int get_factor() const {
            return factor;
        }

        // of the power, 1 out of the demon mode
        [[nodiscard]] double get_boost() const {
            return boost;
        }

        // how many times the element of dual blades is cut
        [[nodiscard]] int get_element_cuts() const {
            return element_cuts;
        }

        [[nodiscard]] bool is_always_critical() const {
            return critical;
        }

        // lands in the good part of the swing
        [[nodiscard]] bool is_well_timed() const {
            return well_timed;
        }
    };
} // user_data

#endif //MHFU_APP_SWING_H
