//
// The ammo of the bowguns and the arrows of the bows.
//

#ifndef MHFU_APP_SHOT_BOOK_H
#define MHFU_APP_SHOT_BOOK_H

#include <algorithm>
#include <cstddef>
#include <map>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "ammo.h"
#include "arrow.h"

namespace user_data {
    class shot_book {
    private:
        //// these fields cannot be changed
        std::vector<ammo> kinds;
        std::map<int, std::vector<arrow>> arrows;
        std::map<int, int> poison;
        ////

    public:
        // without anything of the game
        shot_book() = default;

        shot_book(std::vector<ammo> kinds, std::map<int, std::vector<arrow>> arrows, std::map<int, int> poison) : kinds(std::move(kinds)), arrows(std::move(arrows)), poison(std::move(poison)) {
        }

        // in the order of the game
        [[nodiscard]] const std::vector<ammo>& get_kinds() const {
            return kinds;
        }

        // out_of_range for an id that is not there, and so for the others
        [[nodiscard]] const ammo& ammo_of(const int id) const {
            const auto found = std::ranges::find(kinds, id, &ammo::get_id);
            if (found == kinds.end()) {
                throw std::out_of_range("The game data has no ammo " + std::to_string(id));
            }
            return *found;
        }

        // by the kind of a bow_shot
        [[nodiscard]] const std::vector<arrow>& arrows_of(const int kind) const {
            return arrows.at(kind);
        }

        // of one arrow with the coating of a status, before the charge
        [[nodiscard]] int status_of(const int kind) const {
            return poison.at(kind);
        }
    };
} // user_data

#endif //MHFU_APP_SHOT_BOOK_H
