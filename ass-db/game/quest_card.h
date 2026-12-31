//
// The pictures of the card on which the game shows a quest: the parchment, the signs of the types and of the zones.
//

#ifndef MHFU_ASS_DB_QUEST_CARD_H
#define MHFU_ASS_DB_QUEST_CARD_H

#include <cstddef>
#include <string>
#include <vector>

#include "icon_sheet.h"
#include "loaded_module.h"
#include "map_sheet.h"

namespace game {
    // the subfile with the signs, the parchment is with the marks of the quest screen
    constexpr std::size_t sign_subfile = 59;

    // parchment, a name of quest_type, hunting_other for every second sign of a hunt or zone_<map_sheet::sign>
    struct card_picture {
        std::string name;
        rgba_image image;
    };

    // fills in map_sheet::sign, runtime_error for a map without one
    void read_signs(const loaded_module& lobby, std::vector<map_sheet>& maps);

    // from the images of the status subfile and of the sign subfile
    [[nodiscard]] std::vector<card_picture> read_card_pictures(const std::string& eboot, const std::vector<rgba_image>& marks, const std::vector<rgba_image>& signs, const std::vector<map_sheet>& maps);
}

#endif //MHFU_ASS_DB_QUEST_CARD_H
