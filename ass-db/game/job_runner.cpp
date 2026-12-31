#include "job_runner.h"

#include <algorithm>
#include <condition_variable>
#include <exception>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

void game::work_off(const std::size_t count, const motion_watch& watch, const std::function<void(std::size_t number, const std::stop_token& stop)>& work) {
    std::mutex guard;
    std::condition_variable changed;
    std::size_t next = 0;
    std::size_t done = 0;
    std::size_t running = 0;
    std::exception_ptr error;
    std::stop_source stop;
    const std::stop_callback pass_on(watch.stop, [&stop] { stop.request_stop(); });

    const auto run = [&] {
        if (watch.thread_started) {
            watch.thread_started();
        }
        const std::stop_token token = stop.get_token();
        while (true) {
            std::size_t mine = 0;
            {
                const std::scoped_lock lock(guard);
                if (next == count || token.stop_requested()) {
                    running--;
                    changed.notify_all();
                    return;
                }
                mine = next++;
            }
            try {
                work(mine, token);
            }
            catch (...) {
                const std::scoped_lock lock(guard);
                // the others stop because of the first one, theirs is no news
                if (!stop.stop_requested()) {
                    error = std::current_exception();
                    stop.request_stop();
                }
                continue;
            }
            const std::scoped_lock lock(guard);
            done++;
            changed.notify_all();
        }
    };

    const std::size_t wanted = watch.threads > 0 ? watch.threads : std::max(1U, std::thread::hardware_concurrency());
    std::vector<std::jthread> workers;
    running = std::min(wanted, count);
    for (std::size_t number = running; number > 0; number--) {
        workers.emplace_back(run);
    }
    // also when the caller throws while it is told how far this is
    const std::unique_ptr<std::stop_source, decltype([](std::stop_source* source) { source->request_stop(); })> at_the_end(&stop);
    std::unique_lock lock(guard);
    for (std::size_t reported = 0; running > 0 || reported != done; ) {
        changed.wait(lock, [&] { return running == 0 || done != reported; });
        if (done != reported) {
            reported = done;
            if (watch.progress) {
                lock.unlock();
                watch.progress(static_cast<int>(reported), static_cast<int>(count));
                lock.lock();
            }
        }
    }
    if (error) {
        std::rethrow_exception(error);
    }
    if (stop.stop_requested()) {
        throw reading_stopped();
    }
}
