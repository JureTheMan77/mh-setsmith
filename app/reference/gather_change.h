//
// A point that gives something else in a quest than in the others of its rank.
//

#ifndef MHFU_APP_GATHER_CHANGE_H
#define MHFU_APP_GATHER_CHANGE_H

#include <utility>
#include <vector>

#include "chance_row.h"

namespace user_data {
    class gather_change {
    private:
        //// these fields cannot be changed
        int point_id;
        std::vector<chance_row> rows;
        ////

    public:
        gather_change(const int point_id, std::vector<chance_row> rows) : point_id(point_id), rows(std::move(rows)) {
        }

        // gather_point::get_id
        [[nodiscard]] int get_point_id() const {
            return point_id;
        }

        // empty when the quest does not have the point
        [[nodiscard]] const std::vector<chance_row>& get_rows() const {
            return rows;
        }
    };
} // user_data

#endif //MHFU_APP_GATHER_CHANGE_H
