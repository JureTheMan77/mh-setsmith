//
// A picture of the game: the map of a zone or a part of the card of a quest.
//

#ifndef MHFU_APP_GAME_PICTURE_H
#define MHFU_APP_GAME_PICTURE_H

#include <string>
#include <utility>

namespace user_data {
    class game_picture {
    private:
        //// these fields cannot be changed
        int width;
        int height;
        std::string pixels;
        ////

    public:
        game_picture(const int width, const int height, std::string pixels) : width(width), height(height), pixels(std::move(pixels)) {
        }

        [[nodiscard]] int get_width() const {
            return width;
        }

        [[nodiscard]] int get_height() const {
            return height;
        }

        // RGBA, row after row
        [[nodiscard]] const std::string& get_pixels() const {
            return pixels;
        }
    };
} // user_data

#endif //MHFU_APP_GAME_PICTURE_H
