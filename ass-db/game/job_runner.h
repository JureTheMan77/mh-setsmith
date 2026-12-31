//
// Many independent pieces of work on all cores.
//

#ifndef MHFU_ASS_DB_JOB_RUNNER_H
#define MHFU_ASS_DB_JOB_RUNNER_H

#include <cstddef>
#include <functional>
#include <stop_token>

#include "motion_watch.h"

namespace game {
    // Calls the work for every number below the count, the threads take them in turn. The caller waits and reports.
    // Throws the first error of the work, or reading_stopped when it was asked to stop.
    void work_off(std::size_t count, const motion_watch& watch, const std::function<void(std::size_t number, const std::stop_token& stop)>& work);
}

#endif //MHFU_ASS_DB_JOB_RUNNER_H
