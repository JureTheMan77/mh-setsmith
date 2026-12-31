//
// What a subject of the reference is elsewhere in the window, and how it looks
//

#ifndef SETSMITH_REFERENCE_THING_H
#define SETSMITH_REFERENCE_THING_H

#include <optional>
#include <vector>

#include "reference/reference_subject.h"
#include "reference_data.h"
#include "shown_gear.h"
#include "thing_look.h"

// nothing for what only the reference shows
[[nodiscard]] std::optional<shown_thing> thing_of(const user_data::reference_subject& subject);

// the subject has to be in the data
[[nodiscard]] thing_look look_of(const reference_data& data, const user_data::reference_subject& subject);

// the monsters a quest wants besides the one in its look, nothing for the others
[[nodiscard]] std::vector<thing_look> more_targets_of(const reference_data& data, const user_data::reference_subject& subject);

#endif //SETSMITH_REFERENCE_THING_H
