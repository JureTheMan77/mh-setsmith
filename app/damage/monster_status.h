//
// How paralysis, stun or sleep builds up in a monster and how long it lasts. Times are frames, 30 in a second.
//

#ifndef MHFU_APP_MONSTER_STATUS_H
#define MHFU_APP_MONSTER_STATUS_H

#include "status_kind.h"

namespace user_data {
    class monster_status {
    private:
        //// these fields cannot be changed
        status_kind kind;
        int threshold;
        int drain_frames;
        int drain;
        int growth;
        double length;
        double raised;
        ////

    public:
        monster_status(const status_kind kind, const int threshold, const int drain_frames, const int drain, const int growth, const double length, const double raised = 0)
            : kind(kind), threshold(threshold), drain_frames(drain_frames), drain(drain), growth(growth), length(length), raised(raised) {
        }

        [[nodiscard]] status_kind get_kind() const {
            return kind;
        }

        [[nodiscard]] int get_threshold() const {
            return threshold;
        }

        // what built up falls by get_drain this often
        [[nodiscard]] int get_drain_frames() const {
            return drain_frames;
        }

        [[nodiscard]] int get_drain() const {
            return drain;
        }

        // of the threshold after each time
        [[nodiscard]] int get_growth() const {
            return growth;
        }

        [[nodiscard]] double get_length() const {
            return length;
        }

        // the part of the length when raw damage counts more
        [[nodiscard]] double get_raised() const {
            return raised;
        }
    };
} // user_data

#endif //MHFU_APP_MONSTER_STATUS_H
