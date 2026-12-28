//
// The parts of a fight in which a monster moves in its own way.
//

#ifndef MHFU_APP_FIGHT_PHASE_H
#define MHFU_APP_FIGHT_PHASE_H

#include <cstddef>

#include "status_kind.h"

namespace user_data {
    enum class fight_phase { calm, rage, paralysed, stunned, asleep };

    inline constexpr std::size_t fight_phase_count = 5;

    [[nodiscard]] constexpr fight_phase phase_of(const status_kind kind) {
        switch (kind) {
            case status_kind::paralysis: return fight_phase::paralysed;
            case status_kind::stun: return fight_phase::stunned;
            case status_kind::sleep: break;
        }
        return fight_phase::asleep;
    }
} // user_data

#endif //MHFU_APP_FIGHT_PHASE_H
