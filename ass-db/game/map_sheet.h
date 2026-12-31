//
// A map of the quests: its name, its picture and its areas.
//

#ifndef MHFU_ASS_DB_MAP_SHEET_H
#define MHFU_ASS_DB_MAP_SHEET_H

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace game {
    struct map_area {
        int room; // as the game counts them over all maps
        std::optional<int> label; // the number on the picture, 0 for the camp, nothing for an area the picture does not show
    };

    struct map_sheet {
        int number;
        std::string name;
        std::size_t picture; // the subfile with it, by day and night often the same
        std::vector<map_area> areas; // the camp first
        bool charted; // false when nobody knows what of the picture is which area
    };
}

#endif //MHFU_ASS_DB_MAP_SHEET_H
