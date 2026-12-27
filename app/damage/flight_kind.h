//
// What happens to a shot when it hits.
//

#ifndef MHFU_APP_FLIGHT_KIND_H
#define MHFU_APP_FLIGHT_KIND_H

namespace user_data {
    enum class flight_kind {
        ends,
        goes_through, // slower than before
        bounces, // off the sphere it hit
        bursts // it swells as it flies and hits every time it does
    };
} // user_data

#endif //MHFU_APP_FLIGHT_KIND_H
