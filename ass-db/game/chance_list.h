//
// Items of which the game gives one, each with its own chance.
//

#ifndef MHFU_ASS_DB_CHANCE_LIST_H
#define MHFU_ASS_DB_CHANCE_LIST_H

#include <compare>
#include <string>
#include <vector>

namespace game {
    struct chance_item {
        int item_index;
        int amount;
        int chance; // in percent

        auto operator<=>(const chance_item&) const = default;
    };

    using chance_list = std::vector<chance_item>;

    // runtime_error that names what when the chances do not add up or the game has no such item
    void check_chances(const chance_list& list, int item_count, const std::string& what, int expected = 100);
}

#endif //MHFU_ASS_DB_CHANCE_LIST_H
