//
// What the window calls the parts of the monsters.
//

#ifndef SETSMITH_PART_WORDS_H
#define SETSMITH_PART_WORDS_H

#include <QString>

#include "damage/body_part.h"

[[nodiscard]] QString part_word(user_data::body_part part);

#endif //SETSMITH_PART_WORDS_H
