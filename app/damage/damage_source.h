//
// What the damage of a weapon comes from.
//

#ifndef MHFU_APP_DAMAGE_SOURCE_H
#define MHFU_APP_DAMAGE_SOURCE_H

#include <cstddef>

namespace user_data {
    enum class damage_source { attack, sharpness, critical_hits, element, arrows, critical_distance, normal_shot, bowgun, shells, songs };

    inline constexpr std::size_t damage_source_count = 10;
} // user_data

#endif //MHFU_APP_DAMAGE_SOURCE_H
