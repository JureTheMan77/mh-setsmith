//
// A listener the window can stop, and that remembers how many branches the search told
//

#ifndef MHFU_APP_STOPPABLE_LISTENER_H
#define MHFU_APP_STOPPABLE_LISTENER_H

#include <atomic>
#include <cstddef>
#include <string>

#include "search_logic/search_listener.h"

namespace user_data {
    class stoppable_listener : public search_logic::search_listener {
    private:
        // the flags carry no other data, relaxed order is enough
        std::atomic<bool> stop = false;
        std::atomic<std::size_t> branches_told = 0;

    public:
        void message(const std::string& line) override;

        void many_branches(std::size_t count) override;

        [[nodiscard]] bool should_stop() const override;

        // the count of branches the search told, 0 when it told none
        [[nodiscard]] std::size_t branch_count_told() const;

        void request_stop();
    };
} // user_data

#endif //MHFU_APP_STOPPABLE_LISTENER_H
