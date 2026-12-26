//
// How a class fights with one colour of the blade.
//

#ifndef MHFU_APP_FIGHT_PLAN_H
#define MHFU_APP_FIGHT_PLAN_H

#include <optional>
#include <utility>

#include "chain.h"

namespace user_data {
    class fight_plan {
    private:
        //// these fields cannot be changed
        chain cycle;
        std::optional<chain> opening;
        ////

    public:
        explicit fight_plan(chain cycle, std::optional<chain> opening = std::nullopt) : cycle(std::move(cycle)), opening(std::move(opening)) {
        }

        // repeated until the time is up
        [[nodiscard]] const chain& get_cycle() const {
            return cycle;
        }

        // done once in a fight: filling the spirit gauge, the first demon mode, every Wyvern's Fire
        [[nodiscard]] const std::optional<chain>& get_opening() const {
            return opening;
        }
    };
} // user_data

#endif //MHFU_APP_FIGHT_PLAN_H
