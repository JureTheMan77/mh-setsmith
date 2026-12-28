//
// How much of the fight goes to every option of a target_choice.
//

#ifndef MHFU_APP_CHOSEN_SHARES_H
#define MHFU_APP_CHOSEN_SHARES_H

#include <utility>
#include <vector>

namespace user_data {
    class chosen_shares {
    private:
        //// these fields cannot be changed
        double rate;
        std::vector<double> shares;
        ////

    public:
        chosen_shares(const double rate, std::vector<double> shares) : rate(rate), shares(std::move(shares)) {
        }

        // damage in a frame
        [[nodiscard]] double get_rate() const {
            return rate;
        }

        // by the place of the option, less than 1 together when the monster is out of reach at times
        [[nodiscard]] const std::vector<double>& get_shares() const {
            return shares;
        }
    };
} // user_data

#endif //MHFU_APP_CHOSEN_SHARES_H
