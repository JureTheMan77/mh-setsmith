//
// Gives back what the program has freed. The C library of Linux keeps it for every thread, also for those that ended.
//

#ifndef MHFU_FREE_MEMORY_H
#define MHFU_FREE_MEMORY_H

namespace common {
    // after large work that used many threads; does nothing where the system library needs no such call
    void return_free_memory() noexcept;
}

#endif //MHFU_FREE_MEMORY_H
