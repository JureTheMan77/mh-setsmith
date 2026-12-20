//
// an armor piece with what decides whether a hunter may wear it, as the database holds it
//

#ifndef MHFU_SET_SEARCH_ARMOR_PIECE_RECORD_H
#define MHFU_SET_SEARCH_ARMOR_PIECE_RECORD_H
#include <memory>
#include <utility>

#include "armor_piece.h"

namespace data_structures {
    class armor_piece_record {
    private:
        std::shared_ptr<const armor_piece> piece;
        bool male;
        bool female;
        bool blademaster;
        bool gunner;
        int rarity;

    public:
        armor_piece_record(std::shared_ptr<const armor_piece> piece, const bool male, const bool female, const bool blademaster, const bool gunner, const int rarity)
            : piece(std::move(piece)), male(male), female(female), blademaster(blademaster), gunner(gunner), rarity(rarity) {
        }

        [[nodiscard]] const std::shared_ptr<const armor_piece>& get_piece() const {
            return piece;
        }

        [[nodiscard]] bool is_male() const {
            return male;
        }

        [[nodiscard]] bool is_female() const {
            return female;
        }

        [[nodiscard]] bool is_blademaster() const {
            return blademaster;
        }

        [[nodiscard]] bool is_gunner() const {
            return gunner;
        }

        [[nodiscard]] int get_rarity() const {
            return rarity;
        }
    };
} // data_structures

#endif //MHFU_SET_SEARCH_ARMOR_PIECE_RECORD_H
