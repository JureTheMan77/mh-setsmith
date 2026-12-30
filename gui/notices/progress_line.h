//
// The line beside the progress bar: percent, time so far and time left.
//

#ifndef SETSMITH_PROGRESS_LINE_H
#define SETSMITH_PROGRESS_LINE_H

#include <chrono>
#include <cstddef>

#include <QString>

// count 0 means the units are not known yet; the time left needs 3 s and one finished unit
[[nodiscard]] QString progress_line(std::size_t done, std::size_t count, std::chrono::milliseconds elapsed);

#endif //SETSMITH_PROGRESS_LINE_H
