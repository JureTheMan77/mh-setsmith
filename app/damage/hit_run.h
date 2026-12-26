//
// A stretch of the fight with its hits, spread evenly over it.
//

#ifndef MHFU_APP_HIT_RUN_H
#define MHFU_APP_HIT_RUN_H

namespace user_data {
    class hit_run {
    private:
        //// these fields cannot be changed
        double from;
        double frames;
        double hits;
        ////

    public:
        hit_run(const double from, const double frames, const double hits) : from(from), frames(frames), hits(hits) {
        }

        [[nodiscard]] double get_from() const {
            return from;
        }

        [[nodiscard]] double get_frames() const {
            return frames;
        }

        [[nodiscard]] double get_hits() const {
            return hits;
        }
    };
} // user_data

#endif //MHFU_APP_HIT_RUN_H
