//
// One icon of the game as setsmith-import cut it, white and grey, the window gives the colour.
//

#ifndef MHFU_APP_ICON_IMAGE_H
#define MHFU_APP_ICON_IMAGE_H

#include <string>
#include <utility>

namespace user_data {
    class icon_image {
    private:
        //// these fields cannot be changed
        std::string name;
        int size;
        int width;
        int height;
        // RGBA, row after row
        std::string pixels;
        ////

    public:
        icon_image(std::string name, const int size, const int width, const int height, std::string pixels)
            : name(std::move(name)), size(size), width(width), height(height), pixels(std::move(pixels)) {
        }

        [[nodiscard]] const std::string& get_name() const {
            return name;
        }

        [[nodiscard]] int get_size() const {
            return size;
        }

        [[nodiscard]] int get_width() const {
            return width;
        }

        [[nodiscard]] int get_height() const {
            return height;
        }

        [[nodiscard]] const std::string& get_pixels() const {
            return pixels;
        }
    };
} // user_data

#endif //MHFU_APP_ICON_IMAGE_H
