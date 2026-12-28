//
// Where the parts of a monster are for some of the time.
//

#ifndef MHFU_APP_BODY_STANCE_H
#define MHFU_APP_BODY_STANCE_H

#include <cstddef>
#include <optional>
#include <utility>
#include <vector>

namespace user_data {
    class body_stance {
    private:
        //// these fields cannot be changed
        double share;
        bool near;
        std::vector<std::optional<int>> low;
        ////

    public:
        body_stance(const double share, const bool near, std::vector<std::optional<int>> low) : share(share), near(near), low(std::move(low)) {
        }

        // of the time, all the stances together are 1
        [[nodiscard]] double get_share() const {
            return share;
        }

        // whether a hunter that runs after the monster can touch it
        [[nodiscard]] bool is_near() const {
            return near;
        }

        // how high the part begins, empty when it is under the ground
        [[nodiscard]] std::optional<int> low_of(const std::size_t part) const {
            return part < low.size() ? low.at(part) : std::nullopt;
        }
    };
} // user_data

#endif //MHFU_APP_BODY_STANCE_H
