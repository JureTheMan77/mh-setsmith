//
// An armor piece in the equipment box of a hunter, once however many copies there are.
//

#ifndef MHFU_APP_OWNED_ARMOR_H
#define MHFU_APP_OWNED_ARMOR_H

#include <string>
#include <utility>

namespace user_data {
    class owned_armor {
    private:
        //// these fields cannot be changed
        int type; // helmet 1 to leggings 5 as ARMOR_PIECES.TYPE
        std::string name;
        int level; // upgrade level of the highest copy
        ////

    public:
        owned_armor(const int type, std::string name, const int level)
            : type(type), name(std::move(name)), level(level) {
        }

        [[nodiscard]] int get_type() const {
            return type;
        }

        [[nodiscard]] const std::string& get_name() const {
            return name;
        }

        [[nodiscard]] int get_level() const {
            return level;
        }
    };
} // user_data

#endif //MHFU_APP_OWNED_ARMOR_H
