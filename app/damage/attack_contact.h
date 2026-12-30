//
// An attack of a monster that reaches a hunter beside one of its parts or far away, as the import saw it.
//

#ifndef MHFU_APP_ATTACK_CONTACT_H
#define MHFU_APP_ATTACK_CONTACT_H

#include <compare>
#include <cstddef>
#include <map>
#include <optional>
#include <vector>

namespace user_data {
    struct attack_contact {
        int kind; // MONSTER_ATTACK.KIND
        int push; // against a shield
        bool needs_guard_inc;
        double frames; // from the first touch to the last
        std::optional<double> away; // to the nearest place it does not reach, none when that is too far
        double count; // in five minutes
        double might = 0; // the health it takes without defence, before the rank and the rage
    };

    // where the hunter is
    struct attack_place {
        bool enraged;
        bool far; // the hunter shoots
        std::size_t part;

        auto operator<=>(const attack_place&) const = default;
    };

    using attack_contacts = std::map<attack_place, std::vector<attack_contact>>;
} // user_data

#endif //MHFU_APP_ATTACK_CONTACT_H
