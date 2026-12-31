//
// What an open quest file tells the hunter: its texts, its money and what it gives.
//

#ifndef MHFU_ASS_DB_QUEST_SHEET_H
#define MHFU_ASS_DB_QUEST_SHEET_H

#include <map>
#include <string>
#include <vector>

#include "loaded_module.h"
#include "quest.h"

namespace game {
    // what the quests point to outside their files
    struct quest_words {
        int item_count;
        std::vector<std::string> requirements; // the first one asks for nothing
        std::map<int, int> areas; // how many a map has
    };

    // runtime_error with the number of the quest when something does not add up
    [[nodiscard]] quest read_quest_sheet(const loaded_module& eboot, const std::string& open, int id, const quest_words& words);
}

#endif //MHFU_ASS_DB_QUEST_SHEET_H
