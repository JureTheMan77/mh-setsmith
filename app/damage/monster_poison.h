//
// How poison builds up in a monster and what it does. Times are frames, 30 in a second.
//

#ifndef MHFU_APP_MONSTER_POISON_H
#define MHFU_APP_MONSTER_POISON_H

namespace user_data {
    class monster_poison {
    private:
        //// these fields cannot be changed
        int threshold;
        int drain_frames;
        int drain;
        double tick_damage;
        int length;
        int tick_frames;
        int growth;
        int most_growths = 0;
        ////

    public:
        monster_poison(const int threshold, const int drain_frames, const int drain, const double tick_damage, const int length, const int tick_frames, const int growth)
            : threshold(threshold), drain_frames(drain_frames), drain(drain), tick_damage(tick_damage), length(length), tick_frames(tick_frames), growth(growth) {
        }

        // the same poison that takes so many times as much
        [[nodiscard]] monster_poison stronger(const double times) const {
            monster_poison out = *this;
            out.tick_damage *= times;
            return out;
        }

        // the threshold grows at most so many times
        [[nodiscard]] monster_poison with_growths(const int most) const {
            monster_poison out = *this;
            out.most_growths = most;
            return out;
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

        [[nodiscard]] double get_tick_damage() const {
            return tick_damage;
        }

        [[nodiscard]] int get_length() const {
            return length;
        }

        [[nodiscard]] int get_tick_frames() const {
            return tick_frames;
        }

        // the damage in a frame while it lasts, the first tick comes at once
        [[nodiscard]] double get_rate() const {
            return length > 1 ? ((length - 2) / tick_frames + 1) * tick_damage / length : 0;
        }

        // of the threshold after each poisoning
        [[nodiscard]] int get_growth() const {
            return growth;
        }

        [[nodiscard]] int get_most_growths() const {
            return most_growths;
        }
    };
} // user_data

#endif //MHFU_APP_MONSTER_POISON_H
