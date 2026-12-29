//
// What the hunter does about an attack: dodge, guard, step out of it or take it, whatever is over the soonest.
//

#ifndef MHFU_APP_ATTACK_ANSWER_H
#define MHFU_APP_ATTACK_ANSWER_H

#include <span>

#include "attack_contact.h"
#include "attacker.h"
#include "lost_time.h"
#include "move_book.h"
#include "target.h"

namespace user_data {
    struct answer {
        double frames; // without an attack of the hunter
        double sharpness = 0;
        double stamina = 0;
    };

    // The hunter always sees the attack coming. The health it costs does not count.
    [[nodiscard]] answer cheapest_answer(const attacker& weapon, const attack_contact& contact, const move_book& book);

    // the part of the time the answers take, with the whetstones for a guard and the stamina an archer waits for; some of it is always left
    [[nodiscard]] double lost_share(const attacker& weapon, std::span<const attack_contact> contacts, const move_book& book);

    [[nodiscard]] lost_time lost_times(const attacker& weapon, const target& monster, const move_book& book);
} // user_data

#endif //MHFU_APP_ATTACK_ANSWER_H
