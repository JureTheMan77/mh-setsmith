//
// What Trenya brings of one item, whatever the amount.
//

#ifndef MHFU_APP_TRENYA_ITEM_H
#define MHFU_APP_TRENYA_ITEM_H

#include <utility>
#include <vector>

#include "trenya_row.h"

namespace user_data {
    class trenya_item {
    private:
        //// these fields cannot be changed
        std::vector<trenya_row> rows;
        ////

    public:
        // one row for every amount, at least one
        explicit trenya_item(std::vector<trenya_row> rows) : rows(std::move(rows)) {
        }

        [[nodiscard]] int get_item_id() const {
            return rows.front().get_item_id();
        }

        // the smallest amount first
        [[nodiscard]] const std::vector<trenya_row>& get_rows() const {
            return rows;
        }

        // of any amount, in percent; a thing he brings has one of them
        [[nodiscard]] double get_chance() const {
            double out = 0;
            for (const trenya_row& row : rows) {
                out += row.get_chance();
            }
            return out;
        }
    };
} // user_data

#endif //MHFU_APP_TRENYA_ITEM_H
