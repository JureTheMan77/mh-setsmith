//
// A save of the game with both layers taken off.
//

#ifndef MHFU_APP_UNLOCKED_SAVE_H
#define MHFU_APP_UNLOCKED_SAVE_H

#include <string>
#include <utility>

namespace save_game {
    enum class region { japan, western };

    class unlocked_save {
    private:
        //// these fields cannot be changed
        region from;
        std::string data; // without the SHA1 at its end
        ////

    public:
        unlocked_save(const region from, std::string data) : from(from), data(std::move(data)) {
        }

        [[nodiscard]] region get_region() const {
            return from;
        }

        [[nodiscard]] const std::string& get_data() const {
            return data;
        }
    };
}

#endif //MHFU_APP_UNLOCKED_SAVE_H
