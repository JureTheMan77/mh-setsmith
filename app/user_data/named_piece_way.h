//
// The way to a piece of a goal by name: how it is got and which recipe.
//

#ifndef MHFU_APP_NAMED_PIECE_WAY_H
#define MHFU_APP_NAMED_PIECE_WAY_H

#include "data_structures/step_kind.h"

namespace user_data {
    class named_piece_way {
    private:
        data_structures::step_kind kind;
        int variant; // the recipe from 0 within forge or within ticket, otherwise 0

    public:
        named_piece_way(const data_structures::step_kind kind, const int variant) : kind(kind), variant(variant) {
        }

        [[nodiscard]] data_structures::step_kind get_kind() const {
            return kind;
        }

        [[nodiscard]] int get_variant() const {
            return variant;
        }

        [[nodiscard]] bool operator==(const named_piece_way&) const = default;
    };
} // user_data

#endif //MHFU_APP_NAMED_PIECE_WAY_H
