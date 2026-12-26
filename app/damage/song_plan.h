//
// Which songs last at what time of the fight and when they are played again.
//

#ifndef MHFU_APP_SONG_PLAN_H
#define MHFU_APP_SONG_PLAN_H

#include <limits>
#include <map>
#include <set>

#include "attacker.h"
#include "move_book.h"
#include "recital.h"

namespace user_data {
    class song_plan {
    public:
        static constexpr double never = std::numeric_limits<double>::infinity();

    private:
        struct length {
            double full;
            double more; // playing it again adds this
        };

        std::map<int, length> lengths;
        std::map<int, double> ends;
        std::set<int> kept;
        int most;
        bool together;
        int replays = 0;
        double frames = 0;

    public:
        // Every song the horn has is played twice before the fight. Those to keep are played again before they end, at most so many times,
        // together all at once or each only when none of it is wasted.
        song_plan(const attacker& weapon, const move_book& book, std::set<int> kept, int most, bool together);

        // the effects at that frame of the fight
        [[nodiscard]] std::set<int> active_at(double frame) const;

        // the next frame after this one an effect ends in
        [[nodiscard]] double next_end(double frame) const;

        // what to play the next time, nothing when no song has to be played before the end of the fight
        [[nodiscard]] std::set<int> next_songs(double frame) const;

        // the last frame the songs can begin in without a break
        [[nodiscard]] double latest_start(const recital& songs) const;

        void play(const recital& songs, double frame);

        [[nodiscard]] int get_replays() const {
            return replays;
        }

        // spent on playing
        [[nodiscard]] double get_frames() const {
            return frames;
        }
    };
} // user_data

#endif //MHFU_APP_SONG_PLAN_H
