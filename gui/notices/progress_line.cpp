#include "progress_line.h"

namespace {
    QString time_text(const std::chrono::milliseconds time) {
        const long long seconds = std::chrono::duration_cast<std::chrono::seconds>(time).count();
        return seconds < 60 ? qtTrId("time.seconds").arg(seconds) : qtTrId("time.minutes-seconds").arg(seconds / 60).arg(seconds % 60);
    }
}

QString progress_line(const std::size_t done, const std::size_t count, const std::chrono::milliseconds elapsed) {
    if (count == 0) {
        return time_text(elapsed);
    }
    const QString out = QString::number(done * 100 / count) + "% · " + time_text(elapsed);
    if (elapsed < std::chrono::seconds(3) || done == 0 || done > count) {
        return out;
    }
    return out + " · " + qtTrId("time.left").arg(time_text(elapsed * static_cast<long long>(count - done) / static_cast<long long>(done)));
}
