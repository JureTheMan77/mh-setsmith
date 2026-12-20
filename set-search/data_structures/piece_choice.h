//
// one way to get an armor piece: owned, forged with a recipe or bought from the Felyne
//

#ifndef MHFU_SET_SEARCH_PIECE_CHOICE_H
#define MHFU_SET_SEARCH_PIECE_CHOICE_H

#include "step_kind.h"

namespace data_structures {
    class piece_choice {
    private:
        //// these fields cannot be changed
        int piece_id;
        step_kind kind;
        int variant; // the recipe from 0 within forge or within ticket, otherwise 0
        ////

    public:
        piece_choice(const int piece_id, const step_kind kind, const int variant)
            : piece_id(piece_id), kind(kind), variant(variant) {
        }

        [[nodiscard]] int get_piece_id() const {
            return piece_id;
        }

        [[nodiscard]] step_kind get_kind() const {
            return kind;
        }

        [[nodiscard]] int get_variant() const {
            return variant;
        }

        [[nodiscard]] bool operator==(const piece_choice&) const = default;
    };
} // data_structures

#endif //MHFU_SET_SEARCH_PIECE_CHOICE_H
