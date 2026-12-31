//
// What builds up in a monster until it takes hold.
//

#ifndef MHFU_APP_CREATURE_STATUS_H
#define MHFU_APP_CREATURE_STATUS_H

namespace user_data {
    enum class ailment { poison, paralysis, sleep, stun };

    class creature_status {
    private:
        //// these fields cannot be changed
        ailment kind;
        int threshold;
        int growth; // of the threshold after each time
        int drain;
        int drain_frames; // what built up falls by the drain this often, 30 a second
        ////

    public:
        creature_status(const ailment kind, const int threshold, const int growth, const int drain, const int drain_frames)
            : kind(kind), threshold(threshold), growth(growth), drain(drain), drain_frames(drain_frames) {
        }

        [[nodiscard]] ailment get_kind() const {
            return kind;
        }

        [[nodiscard]] int get_threshold() const {
            return threshold;
        }

        [[nodiscard]] int get_growth() const {
            return growth;
        }

        [[nodiscard]] int get_drain() const {
            return drain;
        }

        [[nodiscard]] int get_drain_frames() const {
            return drain_frames;
        }
    };
} // user_data

#endif //MHFU_APP_CREATURE_STATUS_H
