//
// What the window says about the fights.
//

#ifndef SETSMITH_FIGHT_WORDS_H
#define SETSMITH_FIGHT_WORDS_H

#include <optional>
#include <string>

#include <QString>

#include "fight_view.h"

// the line of the strip, empty when they are over
[[nodiscard]] QString fight_line(const fight_view& view);

// why there is no damage against the monster yet
[[nodiscard]] QString waiting_line(const fight_view& view, const std::string& monster);

#endif //SETSMITH_FIGHT_WORDS_H
