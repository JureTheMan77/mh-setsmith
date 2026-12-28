//
// A fight from one event to the next: the monster gets angry, lies, is poisoned or dies, and the hunter hits what pays the most until then.
//

#ifndef MHFU_APP_FIGHT_COURSE_H
#define MHFU_APP_FIGHT_COURSE_H

#include <span>

#include "course_result.h"
#include "move_book.h"
#include "option_rates.h"
#include "target.h"
#include "target_choice.h"

namespace user_data {
    [[nodiscard]] status_rules rules_of(const move_book& book);

    // Until the monster is dead, for five minutes at least and never longer than its quest. When it dies sooner, the same one comes again.
    // The rates are by the places of the options.
    [[nodiscard]] course_result fight_course(const target& monster, const target_choice& choice, std::span<const option_rates> rates, const strong_hit& strongest, const status_rules& rules,
                                              const status_loads& loads = {});
} // user_data

#endif //MHFU_APP_FIGHT_COURSE_H
