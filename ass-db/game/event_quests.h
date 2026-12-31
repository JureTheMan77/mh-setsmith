//
// The event and challenge quests, which FUComplete puts into two sound files of the game.
//

#ifndef MHFU_ASS_DB_EVENT_QUESTS_H
#define MHFU_ASS_DB_EVENT_QUESTS_H

#include <cstddef>
#include <vector>

#include "monster_files.h"
#include "quest_sheet.h"

namespace game {
    constexpr std::size_t event_subfile = 6593;
    constexpr std::size_t challenge_subfile = 6597;

    // runtime_error with the number of the subfile when the quests are not there
    [[nodiscard]] std::vector<quest> read_event_quests(const loaded_module& eboot, const subfile_reader& subfile, const quest_words& words);
}

#endif //MHFU_ASS_DB_EVENT_QUESTS_H
