//
// Watches every monster fight and writes down where its parts are.
//

#ifndef MHFU_ASS_DB_MONSTER_MOTION_H
#define MHFU_ASS_DB_MONSTER_MOTION_H

#include <vector>

#include "monster.h"
#include "monster_files.h"
#include "monster_quests.h"
#include "motion_watch.h"
#include "move_reader.h"

namespace game {
    struct monster_source {
        monster_files files;
        std::vector<monster_place> places; // the fights take turns
    };

    // Fills in the stances and the breaks of the monsters, the sources are in the same order. Throws reading_stopped when it was asked to stop, the monsters are as before then.
    void read_motion(const code_modules& modules, const std::vector<monster_source>& sources, std::vector<monster>& monsters, const motion_watch& watch);

    // the health of a part before the rank of the quest
    [[nodiscard]] int part_health(const loaded_module& task, int kind, int part);
}

#endif //MHFU_ASS_DB_MONSTER_MOTION_H
