//
// What stops a monster for a while.
//

#ifndef MHFU_APP_STATUS_KIND_H
#define MHFU_APP_STATUS_KIND_H

#include <cstddef>

namespace user_data {
    enum class status_kind { paralysis, stun, sleep };

    inline constexpr std::size_t status_count = 3;
} // user_data

#endif //MHFU_APP_STATUS_KIND_H
