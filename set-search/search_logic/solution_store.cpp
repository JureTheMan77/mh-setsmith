//
// Created for the best solutions of the whole search
//

#include "solution_store.h"

#include <algorithm>
#include <functional>
#include <limits>
#include <stdexcept>

namespace search_logic {
    solution_store::solution_store(const std::uint32_t max_solutions)
        : cut(std::numeric_limits<int>::min()), max_solutions(max_solutions) {
        if (max_solutions == 0) {
            throw std::invalid_argument("A solution store has to keep at least one solution");
        }
    }

    void solution_store::add(const data_structures::armor_set& solution) {
        const std::lock_guard<std::mutex> guard(lock);
        solutions.push_back(solution);
        std::ranges::push_heap(solutions, std::greater<>());
        while (solutions.size() > max_solutions) {
            std::ranges::pop_heap(solutions, std::greater<>());
            solutions.pop_back();
        }
        // the cut is published only once the store is full, until then every set is worth searching
        if (solutions.size() == max_solutions) {
            cut.store(solutions.front().get_final_defence(), std::memory_order_relaxed);
        }
    }

    std::vector<data_structures::armor_set> solution_store::take() {
        const std::lock_guard<std::mutex> guard(lock);
        std::vector<data_structures::armor_set> taken = std::move(solutions);
        solutions.clear();
        cut.store(std::numeric_limits<int>::min(), std::memory_order_relaxed);
        return taken;
    }
} // search_logic
