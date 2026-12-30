//
// How the longest part of the reading reports and stops: the fights of the monsters.
//

#ifndef MHFU_ASS_DB_MOTION_WATCH_H
#define MHFU_ASS_DB_MOTION_WATCH_H

#include <cstdint>
#include <functional>
#include <stdexcept>
#include <stop_token>

namespace game {
    class reading_stopped : public std::runtime_error {
    public:
        reading_stopped() : std::runtime_error("The reading of the game was stopped") {}
    };

    struct motion_watch {
        std::function<void(int done, int all)> progress{}; // from the thread of the caller, never backwards
        std::stop_token stop{};
        unsigned int threads = 0; // 0 for one on every core
        std::uint32_t seed = 1; // of the first fight, every fight has its own
        std::function<void()> thread_started{}; // on every thread of the fights, must not throw
    };
}

#endif //MHFU_ASS_DB_MOTION_WATCH_H
