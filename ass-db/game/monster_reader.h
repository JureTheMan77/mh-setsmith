//
// The large monsters from the overlay game_task.
//

#ifndef MHFU_ASS_DB_MONSTER_READER_H
#define MHFU_ASS_DB_MONSTER_READER_H

#include <map>
#include <string>
#include <vector>

#include "monster.h"
#include "loaded_module.h"

namespace game {
    // by kind, the subspecies under their own names; texts is the section of the text archive that lists them twice
    [[nodiscard]] std::vector<std::string> monster_names(const std::vector<std::string>& texts);

    // what a part lets through in the first of the states a monster can be in
    [[nodiscard]] monster_part part_of(const loaded_module& task, int kind, int number);
    [[nodiscard]] monster_poison poison_of(const loaded_module& task, int kind);

    // the small monsters the game lists, by kind with the cell of their picture
    // as the monster list calls it, "Flying Wyvern"; names as of monster_names
    [[nodiscard]] std::string type_of(const loaded_module& eboot, const std::vector<std::string>& texts, const std::vector<std::string>& names, int kind);

    [[nodiscard]] std::map<int, int> small_monster_icons(const loaded_module& eboot);

    // the names are unique, one that the game gives to several gets a number
    [[nodiscard]] std::vector<monster> read_monsters(const loaded_module& eboot, const loaded_module& task, const std::vector<std::string>& names);
}

#endif //MHFU_ASS_DB_MONSTER_READER_H
