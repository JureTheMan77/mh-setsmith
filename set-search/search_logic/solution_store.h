//
// the best solutions of the whole search, shared by every worker
//

#ifndef MHFU_SET_SEARCH_SOLUTION_STORE_H
#define MHFU_SET_SEARCH_SOLUTION_STORE_H
#include <atomic>
#include <cstdint>
#include <functional>
#include <mutex>
#include <vector>

#include "../data_structures/armor_set.h"

namespace search_logic {
    class solution_store {
    private:

        // the final defence of the worst kept solution, the lowest int while the store is not full yet
        // it gets its own cache line, because every worker reads it for every armor set it builds
        alignas(64) std::atomic<int> cut;

        alignas(64) const std::uint32_t max_solutions;
        std::mutex lock;
        // a min heap by std::greater, the front has the smallest defence and is the first to be dropped
        std::vector<data_structures::armor_set> solutions;

    public:
        explicit solution_store(std::uint32_t max_solutions);

        /**
         * the defence a set has to reach to be worth searching, read on the hot path without the lock
         * it only ever rises, because a full min heap drops its worst element on every push
         * a stale read is therefore always lower than the truth, which misses a cut but never drops a solution
         */
        [[nodiscard]] int get_cut() const {
            return cut.load(std::memory_order_relaxed);
        }

        void add(const data_structures::armor_set& solution);

        // hands the solutions over without copying, in no order, and leaves the store empty
        std::vector<data_structures::armor_set> take();
    };
} // search_logic

#endif //MHFU_SET_SEARCH_SOLUTION_STORE_H
