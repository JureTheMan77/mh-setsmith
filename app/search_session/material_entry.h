//
// An item some recipe or armor upgrade needs, with its icon.
//

#ifndef MHFU_APP_MATERIAL_ENTRY_H
#define MHFU_APP_MATERIAL_ENTRY_H

#include <string>
#include <utility>

namespace user_data {
    class material_entry {
    private:
        //// these fields cannot be changed
        int item_id;
        std::string name;
        int icon;
        int colour; // 0xRRGGBB
        int recipe_count; // recipes of pieces, decorations and weapons and armor upgrade steps that need it
        ////

    public:
        material_entry(const int item_id, std::string name, const int icon, const int colour, const int recipe_count)
            : item_id(item_id), name(std::move(name)), icon(icon), colour(colour), recipe_count(recipe_count) {
        }

        [[nodiscard]] int get_item_id() const {
            return item_id;
        }

        [[nodiscard]] const std::string& get_name() const {
            return name;
        }

        [[nodiscard]] int get_icon() const {
            return icon;
        }

        [[nodiscard]] int get_colour() const {
            return colour;
        }

        [[nodiscard]] int get_recipe_count() const {
            return recipe_count;
        }
    };
} // user_data

#endif //MHFU_APP_MATERIAL_ENTRY_H
