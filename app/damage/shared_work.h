//
// One piece of work for all the threads that wait for it: each of them does a part instead of waiting.
//

#ifndef MHFU_APP_SHARED_WORK_H
#define MHFU_APP_SHARED_WORK_H

#include <atomic>
#include <cstddef>
#include <exception>
#include <functional>
#include <mutex>

namespace user_data {
    class shared_work {
    private:
        //// these fields cannot be changed
        std::size_t count;
        ////

        std::atomic<std::size_t> next = 0;
        std::atomic<std::size_t> done = 0;
        std::mutex guard;
        std::exception_ptr failure;

    public:
        explicit shared_work(std::size_t count);

        // Does pieces nobody has taken yet and returns when all of them are done, throws what a piece threw. It has to outlive everyone in here.
        void join(const std::function<void(std::size_t piece)>& work);
    };
} // user_data

#endif //MHFU_APP_SHARED_WORK_H
