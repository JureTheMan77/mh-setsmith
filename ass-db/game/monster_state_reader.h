//
// What stops a monster and what makes it angry.
//

#ifndef MHFU_ASS_DB_MONSTER_STATE_READER_H
#define MHFU_ASS_DB_MONSTER_STATE_READER_H

#include <optional>
#include <vector>

#include "loaded_module.h"
#include "monster.h"

namespace game {
    // only the ones that ever come
    [[nodiscard]] std::vector<monster_status> statuses_of(const loaded_module& task, int kind);

    // none for a monster that does not get angry
    [[nodiscard]] std::optional<monster_rage> rage_of(const loaded_module& task, int kind);

    // before the rank of the quest
    [[nodiscard]] int health_of(const loaded_module& task, int kind);
}

#endif //MHFU_ASS_DB_MONSTER_STATE_READER_H
