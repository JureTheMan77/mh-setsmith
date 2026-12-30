//
// The lowest priority of the system for one thread: it runs only when nobody else needs the processor.
//

#ifndef MHFU_IDLE_THREAD_H
#define MHFU_IDLE_THREAD_H

namespace common {
    // for a thread of one's own, one of a pool would keep it. A system that refuses it leaves the thread as it is.
    void make_this_thread_idle() noexcept;

    [[nodiscard]] bool is_this_thread_idle() noexcept;
}

#endif //MHFU_IDLE_THREAD_H
