//
// The words for the parts of a monster and what they give.
//

#ifndef SETSMITH_CREATURE_WORDS_H
#define SETSMITH_CREATURE_WORDS_H

#include <optional>

#include <QString>

#include "reference/creature_gain.h"
#include "reference/creature_page.h"
#include "reference/creature_status.h"
#include "search_session/weapon_attribute.h"

namespace creature_words {
    // "Fire element"
    [[nodiscard]] QString element_name(user_data::weapon_attribute element);

    // "cut, falls off", empty when every hit counts
    [[nodiscard]] QString break_note(const user_data::creature_break& one);

    // the one the hits have to be of, nothing when none is needed
    [[nodiscard]] std::optional<user_data::weapon_attribute> needed_element(const user_data::creature_break& one);

    // "Head", "Part 7" for one without a name, "Body" for a monster of one part
    [[nodiscard]] QString part_name(int creature_id, const user_data::creature_page& creature, int number);

    // above the items of the gain: "Body ×3", "Capture" or "Head broken"
    [[nodiscard]] QString gain_name(int creature_id, const user_data::creature_page& creature, const user_data::creature_gain& gain);

    // beside a source, whose heading tells the way: "Body ×3" or "Head", empty for a capture
    [[nodiscard]] QString gain_note(int creature_id, const user_data::creature_page& creature, const user_data::creature_gain& gain);

    [[nodiscard]] QString ailment_name(user_data::ailment kind);
}

#endif //SETSMITH_CREATURE_WORDS_H
