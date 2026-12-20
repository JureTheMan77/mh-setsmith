//
// What the window shows while a search runs: the best sets so far, the progress, and the stop
//

#ifndef MHFU_APP_LIVE_RESULTS_H
#define MHFU_APP_LIVE_RESULTS_H

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <utility>
#include <vector>

#include "stoppable_listener.h"

namespace user_data {
    class live_results : public stoppable_listener {
    private:
        // the window never shows more while the search runs, a weak cut finds sets by the billion
        static constexpr std::size_t SHOWN_WHILE_SEARCHING = 200;

        //// these fields cannot be changed
        std::size_t capacity;
        ////
        mutable std::mutex lock;
        // a min heap on the final defence, the worst kept set on top
        std::vector<data_structures::armor_set> best;
        // the final defence of the worst kept set once the heap is full, read without the lock
        std::atomic<int> cut;
        std::atomic<std::size_t> done = 0;
        std::atomic<std::size_t> unit_count = 0;

    public:
        // keeps min(max_solutions, 200)
        explicit live_results(std::uint32_t max_solutions);

        void found(const data_structures::armor_set& set, const std::string& note) override;

        void unit_done(std::size_t done_units, std::size_t units) override;

        // best final defence first
        [[nodiscard]] std::vector<data_structures::armor_set> snapshot() const;

        // done, unit count, (0, 0) before the work is split
        [[nodiscard]] std::pair<std::size_t, std::size_t> progress() const;
    };
} // user_data

#endif //MHFU_APP_LIVE_RESULTS_H
