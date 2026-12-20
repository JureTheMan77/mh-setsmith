#include "live_results.h"

#include <algorithm>
#include <limits>

namespace user_data {
    namespace {
        // std::push_heap makes the largest the top, so the worse set is the larger one
        bool worse_on_top(const data_structures::armor_set& a, const data_structures::armor_set& b) {
            return a.get_final_defence() > b.get_final_defence();
        }
    }

    live_results::live_results(const std::uint32_t max_solutions)
        : capacity(std::min<std::size_t>(max_solutions, SHOWN_WHILE_SEARCHING)), cut(std::numeric_limits<int>::min()) {
        best.reserve(capacity);
    }

    void live_results::found(const data_structures::armor_set& set, const std::string&) {
        // a set no better than the worst kept one changes nothing, most sets end here without the lock
        if (set.get_final_defence() <= cut.load(std::memory_order_relaxed)) {
            return;
        }
        const std::lock_guard<std::mutex> guard(lock);
        if (best.size() == capacity) {
            if (capacity == 0 || set.get_final_defence() <= best.front().get_final_defence()) {
                return;
            }
            std::ranges::pop_heap(best, worse_on_top);
            best.pop_back();
        }
        best.push_back(set);
        std::ranges::push_heap(best, worse_on_top);
        if (best.size() == capacity) {
            cut.store(best.front().get_final_defence(), std::memory_order_relaxed);
        }
    }

    void live_results::unit_done(const std::size_t done_units, const std::size_t units) {
        unit_count.store(units, std::memory_order_relaxed);
        // the workers finish out of order, the count only grows
        std::size_t seen = done.load(std::memory_order_relaxed);
        while (seen < done_units && !done.compare_exchange_weak(seen, done_units, std::memory_order_relaxed)) {
        }
    }

    std::vector<data_structures::armor_set> live_results::snapshot() const {
        std::vector<data_structures::armor_set> copy;
        {
            const std::lock_guard<std::mutex> guard(lock);
            copy = best;
        }
        std::ranges::stable_sort(copy, std::ranges::greater(), &data_structures::armor_set::get_final_defence);
        return copy;
    }

    std::pair<std::size_t, std::size_t> live_results::progress() const {
        return {done.load(std::memory_order_relaxed), unit_count.load(std::memory_order_relaxed)};
    }
} // user_data
