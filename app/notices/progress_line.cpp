#include "progress_line.h"

#include <format>

namespace {
    std::string time_text(const std::chrono::milliseconds time) {
        const long long seconds = std::chrono::duration_cast<std::chrono::seconds>(time).count();
        if (seconds < 60) {
            return std::format("{} s", seconds);
        }
        return std::format("{} min {} s", seconds / 60, seconds % 60);
    }
}

std::string notices::progress_line(const std::size_t done, const std::size_t count, const std::chrono::milliseconds elapsed) {
    if (count == 0) {
        return time_text(elapsed);
    }
    std::string out = std::format("{}% · {}", done * 100 / count, time_text(elapsed));
    if (elapsed >= std::chrono::seconds(3) && done >= 1 && done <= count) {
        out += " · " + time_text(elapsed * static_cast<long long>(count - done) / static_cast<long long>(done)) + " left";
    }
    return out;
}
