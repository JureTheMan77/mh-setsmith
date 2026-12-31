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
    enum class villager { chief, artisan, granny, trenya, nekoht, kitchen, comrade, manager };

    // What a gift takes other than quests. The rewards are the zenny of quests with hunters whose card one has, the first with the same hunter for the first
    // five times and then further, the others with all of them together.
    enum class deed { alchemy, slain, points_spent, meals, comrade_level, comrade_given, rewards_with_one, rewards_with_one_further, rewards, rewards_by_rank };

    struct feat {
        deed kind;
        int number; // how many combinations, the monster, points, the cooks of ten meals, the level, how often or how much zenny

        bool operator==(const feat&) const = default;
    };

    struct gift {
        villager giver;
        int item_index;
        int amount;
        unlock after; // without quests where it is for a feat
        std::optional<feat> reason;
    };

    [[nodiscard]] std::vector<gift> read_gifts(const loaded_module& lobby, const progress_reader& progress, int item_count);
}

#endif //MHFU_ASS_DB_GIFT_READER_H
