//
// How long the fights will still take, told by the ones that are done.
//

#ifndef MHFU_APP_FIGHT_PACE_H
#define MHFU_APP_FIGHT_PACE_H

#include <chrono>
#include <cstddef>
#include <optional>

namespace fights {
    class fight_pace {
    private:
        static constexpr std::size_t least = 3; // fewer say little, some monsters take ten times as long as others

        std::chrono::duration<double> spent{};
        std::size_t done = 0;

    public:
        void add(const std::chrono::duration<double> one) {
            spent += one;
            done++;
        }

        // of so many monsters
        [[nodiscard]] std::optional<std::chrono::duration<double>> left(const std::size_t monsters) const {
            if (done < least) {
                return std::nullopt;
            }
            return spent / done * monsters;
        }
    };
} // fights

#endif //MHFU_APP_FIGHT_PACE_H
