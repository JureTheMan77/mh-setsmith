//
// The steps of one weapon on one part of a monster by the colour of the blade, each counted once.
//

#ifndef MHFU_APP_STEP_BOOK_H
#define MHFU_APP_STEP_BOOK_H

#include <map>
#include <utility>
#include <vector>

#include "attacker.h"
#include "move_book.h"
#include "move_edge.h"
#include "stance.h"
#include "target_part.h"

namespace user_data {
    class step_book {
    private:
        //// these fields cannot be changed
        attacker weapon;
        target_part part;
        const move_book& book; // outlives this
        double poison_of_hit;
        ////
        mutable std::map<std::pair<int, stance>, std::vector<move_edge>> known;

    public:
        // For one thread. The steps have so much damage of poison for every hit, so that a chain is chosen with it.
        step_book(attacker weapon, const target_part& part, const move_book& book, double poison_of_hit = 0);

        // the colour is 0 red to 6 purple, a spirited long sword has more attack
        [[nodiscard]] const std::vector<move_edge>& of(int colour, stance how = stance::plain) const;

        [[nodiscard]] const attacker& get_weapon() const {
            return weapon;
        }

        [[nodiscard]] const target_part& get_part() const {
            return part;
        }

        [[nodiscard]] const move_book& get_book() const {
            return book;
        }

        [[nodiscard]] const std::vector<weapon_move>& get_moves() const {
            return book.moves_of(weapon.get_class());
        }
    };
} // user_data

#endif //MHFU_APP_STEP_BOOK_H
