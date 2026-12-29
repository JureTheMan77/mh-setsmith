//
// How a fight went: how long every target was hit and what happened to the monster.
//

#ifndef MHFU_APP_COURSE_RESULT_H
#define MHFU_APP_COURSE_RESULT_H

#include <array>
#include <cstddef>
#include <optional>
#include <utility>
#include <vector>

#include "fight_phase.h"

namespace user_data {
    struct course_share {
        std::size_t option;
        fight_phase phase;
        bool enraged; // also while it lies
        double frames;
        double raised; // times the raw damage
        double taken; // times all of it, the rank and the rage
        std::optional<std::size_t> load{}; // the place among the status_loads
    };

    class course_result {
    private:
        //// these fields cannot be changed
        double frames;
        std::vector<course_share> shares;
        double damage;
        double poison;
        double sleep_hits;
        std::array<int, status_count> counts;
        double enraged;
        double monsters;
        double lost;
        ////

    public:
        course_result(const double frames, std::vector<course_share> shares, const double damage, const double poison, const double sleep_hits, const std::array<int, status_count>& counts,
                      const double enraged, const double monsters, const double lost = 0)
            : frames(frames), shares(std::move(shares)), damage(damage), poison(poison), sleep_hits(sleep_hits), counts(counts), enraged(enraged), monsters(monsters), lost(lost) {
        }

        // of the whole fight
        [[nodiscard]] double get_frames() const {
            return frames;
        }

        [[nodiscard]] const std::vector<course_share>& get_shares() const {
            return shares;
        }

        // all of it, with the poison and the hits that woke the monster
        [[nodiscard]] double get_damage() const {
            return damage;
        }

        [[nodiscard]] double get_poison() const {
            return poison;
        }

        [[nodiscard]] double get_sleep_hits() const {
            return sleep_hits;
        }

        // how many times
        [[nodiscard]] int get_count(const status_kind kind) const {
            return counts.at(static_cast<std::size_t>(kind));
        }

        // the part of the time
        [[nodiscard]] double get_enraged() const {
            return enraged;
        }

        // slain, with the part of the health the last one lost
        [[nodiscard]] double get_monsters() const {
            return monsters;
        }

        // the part of the time the attacks of the monster took
        [[nodiscard]] double get_lost() const {
            return lost;
        }
    };
} // user_data

#endif //MHFU_APP_COURSE_RESULT_H
