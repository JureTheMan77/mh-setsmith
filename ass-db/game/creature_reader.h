//
// The large and the small monsters for the reference, and how they stand in the quests.
//

#ifndef MHFU_ASS_DB_CREATURE_READER_H
#define MHFU_ASS_DB_CREATURE_READER_H

#include <string>
#include <vector>

#include "creature.h"
#include "loaded_module.h"
#include "map_sheet.h"
#include "monster_files.h"

namespace game {
    // the large ones first, each by kind; texts are the section with the names, names as of monster_names
    [[nodiscard]] std::vector<creature> read_creatures(const loaded_module& eboot, const loaded_module& task, const subfile_reader& subfile, const std::vector<std::string>& texts, const std::vector<std::string>& names, const std::vector<monster>& monsters);

    // Fills the area and the health of the creatures of a quest. Leaves out what is no creature, a rock.
    void settle_creatures(const loaded_module& task, const std::vector<map_sheet>& maps, const std::vector<creature>& known, quest& one);
}

#endif //MHFU_ASS_DB_CREATURE_READER_H
