//
// Whether a monster with little health left goes to sleep, and where.
//

#ifndef MHFU_APP_ROUTE_SLEEP_H
#define MHFU_APP_ROUTE_SLEEP_H

#include <optional>

#include "route_nest.h"

namespace user_data {
    class route_sleep {
    private:
        //// these fields cannot be changed
        bool sleeps;
        std::optional<route_nest> nest;
        ////

    public:
        route_sleep(const bool sleeps, const std::optional<route_nest>& nest) : sleeps(sleeps), nest(nest) {
        }

        // by itself
        [[nodiscard]] bool does_sleep() const {
            return sleeps;
        }

        // nothing when it sleeps wherever it is
        [[nodiscard]] const std::optional<route_nest>& get_nest() const {
            return nest;
        }

        // in the same area
        [[nodiscard]] bool looks_like(const route_sleep& other) const {
            return sleeps == other.sleeps && nest.transform(&route_nest::get_area) == other.nest.transform(&route_nest::get_area);
        }
    };
} // user_data

#endif //MHFU_APP_ROUTE_SLEEP_H
