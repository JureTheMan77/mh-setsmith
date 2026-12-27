//
// The names of weapon values as the window writes them, out_of_range for a value the game does not have.
//

#ifndef MHFU_APP_WEAPON_WORDS_H
#define MHFU_APP_WEAPON_WORDS_H

#include <string>

#include "data_structures/weapon_class.h"
#include "coating_kind.h"
#include "weapon_attribute.h"

namespace user_data {
    [[nodiscard]] std::string attribute_name(weapon_attribute kind);

    // 0 to 9
    [[nodiscard]] std::string reload_name(int reload);

    // 0 to 6
    [[nodiscard]] std::string recoil_name(int recoil);

    // 0 to 14, as bow_shot keeps it
    [[nodiscard]] std::string shot_name(int kind);

    // as weapon_shells keeps them
    [[nodiscard]] std::string shelling_name(int kind, int level);

    [[nodiscard]] std::string coating_name(coating_kind kind);

    // the item, as the game names it
    [[nodiscard]] std::string coating_item(coating_kind kind);

    [[nodiscard]] std::string class_name(data_structures::weapon_class kind);
} // user_data

#endif //MHFU_APP_WEAPON_WORDS_H
