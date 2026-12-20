//
// The first piece, decoration or weapon of a set that the cost tables do not know.
//

#ifndef MHFU_APP_COST_GAP_H
#define MHFU_APP_COST_GAP_H

#include "user_data/cost_row_kind.h"

namespace user_data {
    class cost_gap {
    private:
        //// these fields cannot be changed
        cost_row_kind kind;
        int id;
        ////

    public:
        cost_gap(const cost_row_kind kind, const int id) : kind(kind), id(id) {
        }

        [[nodiscard]] cost_row_kind get_kind() const {
            return kind;
        }

        [[nodiscard]] int get_id() const {
            return id;
        }
    };
} // user_data

#endif //MHFU_APP_COST_GAP_H
