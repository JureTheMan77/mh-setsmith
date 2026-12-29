//
// What the parts of a monster are called. The game has no names for them, these are told from where the spheres of a part are on the body.
//

#ifndef MHFU_APP_PART_NAMES_H
#define MHFU_APP_PART_NAMES_H

#include <string>
#include <vector>

namespace user_data {
    // By MONSTER.ID, in the order of the parts. Empty for a part without a body or one that is not a single place, without any for a monster of one part.
    [[nodiscard]] std::vector<std::string> part_names_of(int monster_id);
} // user_data

#endif //MHFU_APP_PART_NAMES_H
