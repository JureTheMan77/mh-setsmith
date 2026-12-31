#include "spread.h"

#include <algorithm>
#include <tuple>

namespace {
    constexpr int STEP = 2;
    constexpr int FARTHEST = 200;

    // the nearest first
    const std::vector<QPointF>& moves() {
        static const std::vector<QPointF> out = [] {
            std::vector<std::pair<int, int>> steps;
            for (int x = -FARTHEST; x <= FARTHEST; x += STEP) {
                for (int y = -FARTHEST; y <= FARTHEST; y += STEP) {
                    steps.emplace_back(x, y);
                }
            }
            std::ranges::sort(steps, {}, [](const std::pair<int, int>& one) { return std::tuple(one.first * one.first + one.second * one.second, one.second, one.first); });
            std::vector<QPointF> points;
            points.reserve(steps.size());
            for (const auto& [x, y] : steps) {
                points.emplace_back(x, y);
            }
            return points;
        }();
        return out;
    }

    QRectF moved_inside(QRectF one, const QRectF& inside) {
        one.moveLeft(std::clamp(one.left(), inside.left(), std::max(inside.left(), inside.right() - one.width())));
        one.moveTop(std::clamp(one.top(), inside.top(), std::max(inside.top(), inside.bottom() - one.height())));
        return one;
    }
}

std::vector<QRectF> spread(std::vector<QRectF> wanted, const QRectF& inside) {
    for (std::size_t number = 0; number < wanted.size(); number++) {
        const QRectF start = moved_inside(wanted[number], inside);
        wanted[number] = start;
        for (const QPointF& move : moves()) {
            const QRectF tried = start.translated(move);
            if (inside.contains(tried) && std::ranges::none_of(wanted.begin(), wanted.begin() + static_cast<std::ptrdiff_t>(number), [&](const QRectF& other) { return other.intersects(tried); })) {
                wanted[number] = tried;
                break;
            }
        }
    }
    return wanted;
}
