#include "stoppable_listener.h"

namespace user_data {
    void stoppable_listener::message(const std::string&) {
    }

    void stoppable_listener::many_branches(const std::size_t count) {
        branches_told.store(count, std::memory_order_relaxed);
    }

    bool stoppable_listener::should_stop() const {
        return stop.load(std::memory_order_relaxed);
    }

    std::size_t stoppable_listener::branch_count_told() const {
        return branches_told.load(std::memory_order_relaxed);
    }

    void stoppable_listener::request_stop() {
        stop.store(true, std::memory_order_relaxed);
    }
} // user_data
