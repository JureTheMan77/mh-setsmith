//
// What the villagers give for nothing.
//

#ifndef MHFU_ASS_DB_GIFT_READER_H
#define MHFU_ASS_DB_GIFT_READER_H

#include <optional>
#include <vector>

#include "loaded_module.h"
#include "progress_reader.h"
#include "unlock.h"

namespace game {
    struct gift {
        int item_index;
        std::optional<int> amount; // nothing where it depends on the hunter
        std::optional<unlock> after; // nothing where it takes something other than quests
    };

    [[nodiscard]] std::vector<gift> read_gifts(const loaded_module& lobby, const progress_reader& progress, int item_count);
}

#endif //MHFU_ASS_DB_GIFT_READER_H
