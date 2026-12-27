//
// The attributes and coatings as the game data writes them.
//

#ifndef MHFU_APP_ATTRIBUTE_NAME_H
#define MHFU_APP_ATTRIBUTE_NAME_H

#include <string>

#include "coating_kind.h"
#include "weapon_attribute.h"

namespace user_data {
    // runtime_error for a name that is none
    [[nodiscard]] weapon_attribute attribute_named(const std::string& name);
    [[nodiscard]] coating_kind coating_named(const std::string& name);
} // user_data

#endif //MHFU_APP_ATTRIBUTE_NAME_H
