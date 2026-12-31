//
// A part of a monster that breaks and what it takes.
//

#ifndef MHFU_APP_CREATURE_BREAK_H
#define MHFU_APP_CREATURE_BREAK_H

#include <optional>
#include <utility>
#include <vector>

#include "hit_need.h"

namespace user_data {
    class creature_break {
    private:
        //// these fields cannot be changed
        int part;
        int times;
        std::vector<hit_need> needs;
        std::optional<int> below;
        bool all_of_them;
        bool falls_off;
        ////

    public:
        creature_break(const int part, const int times, std::vector<hit_need> needs, const std::optional<int> below, const bool all_of_them, const bool falls_off)
            : part(part), times(times), needs(std::move(needs)), below(below), all_of_them(all_of_them), falls_off(falls_off) {
        }

        // creature_part::get_number
        [[nodiscard]] int get_part() const {
            return part;
        }

        // how often its health has to run out
        [[nodiscard]] int get_times() const {
            return times;
        }

        // all of it in one hit, empty when every hit counts
        [[nodiscard]] const std::vector<hit_need>& get_needs() const {
            return needs;
        }

        // only with less than so many percent of the health of the monster
        [[nodiscard]] std::optional<int> get_below() const {
            return below;
        }

        // both claws or all legs
        [[nodiscard]] bool is_all_of_them() const {
            return all_of_them;
        }

        [[nodiscard]] bool is_falling_off() const {
            return falls_off;
        }

        [[nodiscard]] bool operator==(const creature_break&) const = default;
    };
} // user_data

#endif //MHFU_APP_CREATURE_BREAK_H
