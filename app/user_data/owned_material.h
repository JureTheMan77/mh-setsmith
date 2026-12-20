//
// A material a hunter carries in the item box and the pouch.
//

#ifndef MHFU_APP_OWNED_MATERIAL_H
#define MHFU_APP_OWNED_MATERIAL_H

#include <string>
#include <utility>

namespace user_data {
    class owned_material {
    private:
        //// these fields cannot be changed
        std::string name;
        int count;
        ////

    public:
        owned_material(std::string name, const int count)
            : name(std::move(name)), count(count) {
        }

        [[nodiscard]] const std::string& get_name() const {
            return name;
        }

        [[nodiscard]] int get_count() const {
            return count;
        }
    };
} // user_data

#endif //MHFU_APP_OWNED_MATERIAL_H
