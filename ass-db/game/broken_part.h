//
// Which part of a monster a break is of.
//

#ifndef MHFU_ASS_DB_BROKEN_PART_H
#define MHFU_ASS_DB_BROKEN_PART_H

#include <optional>

namespace game {
    // The part of the resistances for the number of a break. The game ties the breaks to the parts in the code of every kind, so they are written down here.
    // Nothing for one that has a reward but never comes, runtime_error for a break the game does not have.
    [[nodiscard]] std::optional<int> broken_part(int kind, int number);
}

#endif //MHFU_ASS_DB_BROKEN_PART_H
