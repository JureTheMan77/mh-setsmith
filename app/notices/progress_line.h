//
// The line beside the progress bar: percent, time so far and time left.
//

#ifndef MHFU_APP_PROGRESS_LINE_H
#define MHFU_APP_PROGRESS_LINE_H

#include <chrono>
#include <cstddef>
#include <string>

namespace notices {
    // count 0 means the units are not known yet; the time left needs 3 s and one finished unit
    [[nodiscard]] std::string progress_line(std::size_t done, std::size_t count, std::chrono::milliseconds elapsed);
}

#endif //MHFU_APP_PROGRESS_LINE_H
