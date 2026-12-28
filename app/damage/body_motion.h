//
// How a monster moves in a fight, as the import saw it.
//

#ifndef MHFU_APP_BODY_MOTION_H
#define MHFU_APP_BODY_MOTION_H

#include <map>
#include <utility>
#include <vector>

#include "body_stance.h"
#include "fight_phase.h"
#include "part_break.h"

namespace user_data {
    class body_motion {
    private:
        //// these fields cannot be changed
        std::vector<body_stance> stances;
        std::vector<part_break> breaks;
        std::map<fight_phase, std::vector<body_stance>> others;
        ////

    public:
        // stands still, every part in reach
        body_motion() = default;

        // the others are of all but the calm phase
        body_motion(std::vector<body_stance> stances, std::vector<part_break> breaks, std::map<fight_phase, std::vector<body_stance>> others = {}) : stances(std::move(stances)), breaks(std::move(breaks)), others(std::move(others)) {
        }

        // while no part has run out, the calm ones for a phase nobody saw
        [[nodiscard]] const std::vector<body_stance>& get_stances(const fight_phase phase = fight_phase::calm) const {
            const auto found = others.find(phase);
            return found != others.end() ? found->second : stances;
        }

        // only of the parts that make it react
        [[nodiscard]] const std::vector<part_break>& get_breaks() const {
            return breaks;
        }

        [[nodiscard]] bool empty() const {
            return stances.empty();
        }
    };
} // user_data

#endif //MHFU_APP_BODY_MOTION_H
