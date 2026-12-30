#include "shared_work.h"

namespace user_data {
    shared_work::shared_work(const std::size_t count) : count(count) {
    }

    void shared_work::join(const std::function<void(std::size_t piece)>& work) {
        while (next < count) {
            const std::size_t mine = next++;
            if (mine >= count) {
                break;
            }
            try {
                work(mine);
            }
            catch (...) {
                const std::scoped_lock lock(guard);
                failure = std::current_exception();
            }
            if (++done == count) {
                done.notify_all();
            }
        }
        for (std::size_t now = done; now < count; now = done) {
            done.wait(now);
        }
        const std::scoped_lock lock(guard);
        if (failure) {
            std::rethrow_exception(failure);
        }
    }
} // user_data
