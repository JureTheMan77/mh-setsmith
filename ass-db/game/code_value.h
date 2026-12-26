//
// A single number the damage needs, with the place in the game it comes from.
//

#ifndef MHFU_ASS_DB_CODE_VALUE_H
#define MHFU_ASS_DB_CODE_VALUE_H

#include <string>

#include "move_source.h"

namespace game {
    struct code_value_source {
        std::string name; // <subject>.<field>
        place at;
    };

    struct code_value {
        std::string name;
        double value;
    };
}

#endif //MHFU_ASS_DB_CODE_VALUE_H
