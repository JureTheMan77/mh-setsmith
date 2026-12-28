//
// What built up in a monster towards poison or something that stops it.
//

#ifndef MHFU_APP_STATUS_COUNTER_H
#define MHFU_APP_STATUS_COUNTER_H

#include "dose_rate.h"

namespace user_data {
    class status_counter {
    private:
        //// these fields cannot be changed
        double first; // threshold
        int drain_frames;
        int drain;
        int growth;
        int most_growths;
        ////
        double built = 0;
        int growths = 0;

    public:
        // nothing builds up without a threshold
        status_counter(double threshold, int drain_frames, int drain, int growth, int most_growths);

        // never happens
        status_counter() : status_counter(0, 0, 0, 0, 0) {
        }

        [[nodiscard]] bool is_immune() const {
            return first <= 0;
        }

        [[nodiscard]] double get_threshold() const {
            return first + growth * growths;
        }

        [[nodiscard]] int get_growths() const {
            return growths;
        }

        // of the doses in a frame what stays when some of it drains between two of them
        [[nodiscard]] double kept_of(const dose_rate& doses) const;

        [[nodiscard]] double get_left() const {
            return get_threshold() - built;
        }

        void give(double amount);

        // as much as fits while it lasts, one point is always missing
        void give_below(double amount);

        void empty() {
            built = 0;
        }

        // the next time takes more, but only so many times
        void grow();

        // of a new monster
        void restart();
    };
} // user_data

#endif //MHFU_APP_STATUS_COUNTER_H
