//
// The spheres a monster is hit in.
//

#ifndef MHFU_ASS_DB_BODY_READER_H
#define MHFU_ASS_DB_BODY_READER_H

#include <vector>

#include "monster.h"

namespace game {
    // the body nearest to all the others, by how far their spheres are apart, runtime_error without one
    [[nodiscard]] std::vector<body_sphere> most_usual(const std::vector<std::vector<body_sphere>>& seen);
}

#endif //MHFU_ASS_DB_BODY_READER_H
