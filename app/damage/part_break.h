//
// What a monster does when the health of one part runs out.
//

#ifndef MHFU_APP_PART_BREAK_H
#define MHFU_APP_PART_BREAK_H

#include <cstddef>
#include <utility>
#include <vector>

#include "body_stance.h"

namespace user_data {
    class part_break {
    private:
        //// these fields cannot be changed
        std::size_t part; // body_sphere::get_counted
        int health;
        int frames;
        std::vector<body_stance> stances;
        ////

    public:
        part_break(const std::size_t part, const int health, const int frames, std::vector<body_stance> stances) : part(part), health(health), frames(frames), stances(std::move(stances)) {
        }

        [[nodiscard]] std::size_t get_part() const {
            return part;
        }

        // before the rank
        [[nodiscard]] int get_health() const {
            return health;
        }

        // until the monster goes on
        [[nodiscard]] int get_frames() const {
            return frames;
        }

        // of that time
        [[nodiscard]] const std::vector<body_stance>& get_stances() const {
            return stances;
        }
    };
} // user_data

#endif //MHFU_APP_PART_BREAK_H
