//
// One stop for every worker of a search
//

#include "stop_signal.h"

namespace search_logic {
    stop_signal::stop_signal(const search_listener& listener) : listener(listener) {
    }

    bool stop_signal::requested() {
        if (source.stop_requested()) {
            return true;
        }
        if (listener.should_stop()) {
            source.request_stop();
            return true;
        }
        return false;
    }

    void stop_signal::request() {
        source.request_stop();
    }
} // search_logic
