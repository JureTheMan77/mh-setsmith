//
// The way of a large monster through a zone while no hunter is near it.
//

#ifndef MHFU_APP_CREATURE_ROUTE_H
#define MHFU_APP_CREATURE_ROUTE_H

#include <optional>
#include <utility>
#include <vector>

#include "route_nest.h"
#include "route_stay.h"
#include "route_stop.h"
#include "route_way.h"

namespace user_data {
    class creature_route {
    private:
        //// these fields cannot be changed
        std::vector<int> round;
        bool returns;
        std::vector<route_stay> stays;
        std::vector<route_way> ways;
        std::vector<route_stop> chain;
        std::optional<route_nest> nest;
        ////

    public:
        creature_route(std::vector<int> round, const bool returns, std::vector<route_stay> stays, std::vector<route_way> ways, std::vector<route_stop> chain, std::optional<route_nest> nest)
            : round(std::move(round)), returns(returns), stays(std::move(stays)), ways(std::move(ways)), chain(std::move(chain)), nest(std::move(nest)) {
        }

        // the areas it usually goes through, in this order
        [[nodiscard]] const std::vector<int>& get_round() const {
            return round;
        }

        // whether it begins again after the last one
        [[nodiscard]] bool is_round() const {
            return returns;
        }

        // every area it was in, the longest first
        [[nodiscard]] const std::vector<route_stay>& get_stays() const {
            return stays;
        }

        // the most likely first
        [[nodiscard]] const std::vector<route_way>& get_ways() const {
            return ways;
        }

        // the same ways with what they depend on, it begins with the first stop
        [[nodiscard]] const std::vector<route_stop>& get_chain() const {
            return chain;
        }

        // nothing when it never goes to sleep by itself
        [[nodiscard]] const std::optional<route_nest>& get_nest() const {
            return nest;
        }

        // the same chain, wherever it begins, and the same place to sleep
        [[nodiscard]] bool looks_like(const creature_route& other) const;
    };
} // user_data

#endif //MHFU_APP_CREATURE_ROUTE_H
