//
// A place of the Pokke Farm.
//

#ifndef MHFU_APP_FARM_PLACE_H
#define MHFU_APP_FARM_PLACE_H

#include <array>

namespace user_data {
    // the field by the seed that is planted
    enum class farm_place { mine, bugs, net, field, field_red, field_green, field_yellow, cave };

    inline constexpr std::array FARM_PLACES{farm_place::mine, farm_place::bugs, farm_place::net, farm_place::field, farm_place::field_red, farm_place::field_green, farm_place::field_yellow, farm_place::cave};
} // user_data

#endif //MHFU_APP_FARM_PLACE_H
