#include "idle_thread.h"

#ifdef _WIN32
#include <windows.h>
#else
#include <sched.h>
#endif

#ifdef _WIN32
void common::make_this_thread_idle() noexcept {
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_IDLE);
}

bool common::is_this_thread_idle() noexcept {
    return GetThreadPriority(GetCurrentThread()) == THREAD_PRIORITY_IDLE;
}
#else
// 0 is the calling thread in Linux, not the program
void common::make_this_thread_idle() noexcept {
    const sched_param priority{};
    sched_setscheduler(0, SCHED_IDLE, &priority);
}

bool common::is_this_thread_idle() noexcept {
    return sched_getscheduler(0) == SCHED_IDLE;
}
#endif
