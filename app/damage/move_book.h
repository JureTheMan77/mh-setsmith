//
// The moves and the numbers of the game the damage is counted with.
//

#ifndef MHFU_APP_MOVE_BOOK_H
#define MHFU_APP_MOVE_BOOK_H

#include <cstddef>
#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "class_factor.h"
#include "data_structures/weapon_class.h"
#include "shot_book.h"
#include "song.h"
#include "weapon_move.h"

namespace user_data {
    class move_book {
    private:
        //// these fields cannot be changed
        std::map<std::string, double, std::less<>> values;
        std::map<data_structures::weapon_class, class_factor> factors;
        std::map<data_structures::weapon_class, std::vector<weapon_move>> moves;
        std::vector<song> songs;
        shot_book shots;
        ////

    public:
        // without anything of the game
        move_book() = default;

        move_book(std::map<std::string, double, std::less<>> values, std::map<data_structures::weapon_class, class_factor> factors,
                  std::map<data_structures::weapon_class, std::vector<weapon_move>> moves, std::vector<song> songs = {}, shot_book shots = {});

        // a value of CODE_VALUE, out_of_range for a name that is not there
        [[nodiscard]] double get(std::string_view name) const;

        // the same for a value kept by colour, charge or skill, as sharpness.attack.3
        [[nodiscard]] double get(std::string_view name, int number) const;

        // out_of_range for a bow or a bowgun
        [[nodiscard]] const class_factor& factor_of(data_structures::weapon_class kind) const;

        // out_of_range for a class without moves
        [[nodiscard]] const std::vector<weapon_move>& moves_of(data_structures::weapon_class kind) const;

        // how high the hits of the blades get, each height once, from the lowest
        [[nodiscard]] std::vector<int> reaches_of(data_structures::weapon_class kind) const;

        // in the order of the game
        [[nodiscard]] const std::vector<song>& get_songs() const {
            return songs;
        }

        [[nodiscard]] const shot_book& get_shots() const {
            return shots;
        }
    };
} // user_data

#endif //MHFU_APP_MOVE_BOOK_H
