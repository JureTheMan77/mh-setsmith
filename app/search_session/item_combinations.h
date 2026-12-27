//
// The combinations of the game by what they make and by what they take.
//

#ifndef MHFU_APP_ITEM_COMBINATIONS_H
#define MHFU_APP_ITEM_COMBINATIONS_H

#include <map>
#include <vector>

#include "item_combination.h"
#include "common/sqlite_database.h"

namespace user_data {
    class item_combinations {
    private:
        //// these fields cannot be changed
        std::map<int, std::vector<item_combination>> by_result;
        std::map<int, std::vector<item_combination>> by_part;
        ////

    public:
        item_combinations() = default;

        [[nodiscard]] static item_combinations load(const common::sqlite_database& database);

        // in the order of the game, empty for an item nothing makes
        [[nodiscard]] const std::vector<item_combination>& making(int item_id) const;

        // the same for an item that goes into nothing
        [[nodiscard]] const std::vector<item_combination>& using_item(int item_id) const;
    };
} // user_data

#endif //MHFU_APP_ITEM_COMBINATIONS_H
