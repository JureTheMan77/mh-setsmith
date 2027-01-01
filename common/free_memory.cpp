#include "free_memory.h"

// for __GLIBC__
#include <cstdlib>

#ifdef __GLIBC__
#include <malloc.h>
#endif

void common::return_free_memory() noexcept {
#ifdef __GLIBC__
    malloc_trim(0);
#endif
}
