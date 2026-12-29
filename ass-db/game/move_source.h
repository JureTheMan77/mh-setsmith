//
// Where the code of the game holds the numbers of a move. The list is in move_list.cpp.
//

#ifndef MHFU_ASS_DB_MOVE_SOURCE_H
#define MHFU_ASS_DB_MOVE_SOURCE_H

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "move.h"

namespace game {
    enum class place_kind { instruction, step, mask, byte, half, real }; // step is what an addiu adds to a register, mask what an andi keeps

    // a number in the code or, with another kind, in a table of the game
    struct place {
        std::uint32_t address = 0; // 0 is none
        place_kind kind = place_kind::instruction;

        constexpr place() = default;
        constexpr place(const std::uint32_t address, const place_kind kind = place_kind::instruction) : address(address), kind(kind) {}

        [[nodiscard]] constexpr bool given() const {
            return address != 0;
        }
    };

    // one animation of a move, its arguments are read before the call unless they are given
    struct piece_source {
        std::uint32_t call = 0;
        place animation{};
        place blend{};
        place start{};
        place until{}; // the unit the next piece begins at, without it the end of the animation
        place frames{}; // of a looped animation
        int times = 1; // it goes on so often without a stop, after the first time from where the loop begins
        bool lands = false; // the game looks for the ground a step after the frames
        place rise{}; // the speed the hunter flies up with, it goes on until he is down again
        place fall{}; // what a frame takes of that speed
    };

    struct hit_source {
        place record{}; // the call with the number of the hit, or the number in a table, none for all but the blade
        place at{}; // the unit it starts at, when that is not the start of the piece
        std::size_t piece = 0;
        hit_kind kind = hit_kind::blade;
        place factor{};
    };

    constexpr std::size_t last_piece = static_cast<std::size_t>(-1);

    struct next_source {
        std::string name;
        place from{}; // none is the end of the piece
        std::size_t piece = last_piece;
        bool before_end = false; // from counts back from the end
        place charge{};
        place spirit{};
        bool spirit_missing = false; // only when the gauge is below spirit
        std::uint32_t at_once = 0; // the call of 0x09A62A78 that begins it in the same step, any other way takes one more
    };

    struct move_source {
        int weapon_class = 0;
        std::string name{};
        std::string label{};
        std::vector<piece_source> pieces{}; // a move without one counts its time from its start
        std::vector<hit_source> hits{};
        std::vector<next_source> next{};
        bool bounces = true;
        bool held = false; // does not end by itself
        place spirit{};
    };

    // how long the hunter is busy with something no move leads to
    struct busy_source {
        std::string name; // of the CODE_VALUE
        int weapon_class;
        std::vector<piece_source> pieces;
    };
}

#endif //MHFU_ASS_DB_MOVE_SOURCE_H
