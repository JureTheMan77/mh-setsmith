//
// The way a row of the cost is got: a piece choice, a jewel recipe variant or a weapon path.
//

#ifndef MHFU_APP_COST_WAY_H
#define MHFU_APP_COST_WAY_H

#include <variant>

#include "data_structures/piece_choice.h"
#include "weapon_path.h"

namespace user_data {
    using cost_way = std::variant<data_structures::piece_choice, int, weapon_path>;
} // user_data

#endif //MHFU_APP_COST_WAY_H
