//
// One stop for every worker of a search: the listener asks for it, or a worker failed
//

#ifndef MHFU_SET_SEARCH_STOP_SIGNAL_H
#define MHFU_SET_SEARCH_STOP_SIGNAL_H

#include <stop_token>

#include "search_listener.h"

namespace search_logic {
    class stop_signal {
    private:
        const search_listener& listener;
        std::stop_source source;

    public:
        explicit stop_signal(const search_listener& listener);

        // asks the listener until a stop is on, then stays true
        [[nodiscard]] bool requested();

        // a worker failed, the others end at their next check
        void request();
    };
} // search_logic

#endif //MHFU_SET_SEARCH_STOP_SIGNAL_H
