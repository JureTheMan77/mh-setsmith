//
// Doses of poison or something that stops a monster, spread over the time.
//

#ifndef MHFU_APP_DOSE_RATE_H
#define MHFU_APP_DOSE_RATE_H

namespace user_data {
    struct dose_rate {
        double value = 0; // in a frame
        double gap = 0; // frames between two doses
    };
} // user_data

#endif //MHFU_APP_DOSE_RATE_H
