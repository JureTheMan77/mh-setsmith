//
// The large monsters from the overlay game_task.
//

#ifndef MHFU_ASS_DB_MONSTER_READER_H
#define MHFU_ASS_DB_MONSTER_READER_H

#include <string>
#include <vector>

#include "monster.h"
#include "loaded_module.h"

namespace game {
    // by kind, the subspecies under their own names; texts is the section of the text archive that lists them twice
    [[nodiscard]] std::vector<std::string> monster_names(const std::vector<std::string>& texts);

    // the names are unique, one that the game gives to several gets a number
    [[nodiscard]] std::vector<monster> read_monsters(const loaded_module& eboot, const loaded_module& task, const std::vector<std::string>& names);
}

#endif //MHFU_ASS_DB_MONSTER_READER_H
