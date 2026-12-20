//
// A decoration a hunter has, loose in the item box and the pouch or attached to equipment.
//

#ifndef MHFU_APP_OWNED_DECORATION_H
#define MHFU_APP_OWNED_DECORATION_H

#include <string>
#include <utility>

namespace user_data {
    class owned_decoration {
    private:
        //// these fields cannot be changed
        std::string name;
        int in_box; // item box and pouch
        int attached; // in the slots of the equipment box
        ////

    public:
        owned_decoration(std::string name, const int in_box, const int attached)
            : name(std::move(name)), in_box(in_box), attached(attached) {
        }

        [[nodiscard]] const std::string& get_name() const {
            return name;
        }

        [[nodiscard]] int get_in_box() const {
            return in_box;
        }

        [[nodiscard]] int get_attached() const {
            return attached;
        }
    };
} // user_data

#endif //MHFU_APP_OWNED_DECORATION_H
