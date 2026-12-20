//
// runs the cases of a long test on one thread per core
//

#ifndef MHFU_SET_SEARCH_TESTS_IN_PARALLEL_H
#define MHFU_SET_SEARCH_TESTS_IN_PARALLEL_H
#include <algorithm>
#include <atomic>
#include <cstddef>
#include <functional>
#include <thread>
#include <vector>

namespace tests {
    // calls work(index) for every index below count, the cases are drawn beforehand so that the random sequence stays as it was
    inline void in_parallel(const std::size_t count, const std::function<void(std::size_t)>& work) {
        std::atomic<std::size_t> next = 0;
        std::vector<std::jthread> workers;
        for (unsigned int worker = 0; worker < std::max(1u, std::thread::hardware_concurrency()); worker++) {
            workers.emplace_back([&] {
                for (std::size_t index = next++; index < count; index = next++) {
                    work(index);
                }
            });
        }
    }
} // tests

#endif //MHFU_SET_SEARCH_TESTS_IN_PARALLEL_H
