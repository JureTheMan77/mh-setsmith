//
// The map of a zone as the game draws it.
//

#ifndef MHFU_APP_ZONE_PICTURE_H
#define MHFU_APP_ZONE_PICTURE_H

#include <string>
#include <utility>

namespace user_data {
    class zone_picture {
    private:
        //// these fields cannot be changed
        int width;
        int height;
        std::string pixels;
        ////

    public:
        zone_picture(const int width, const int height, std::string pixels) : width(width), height(height), pixels(std::move(pixels)) {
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

#endif //MHFU_APP_ZONE_PICTURE_H
