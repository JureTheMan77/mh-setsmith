//
// What a monster decides on its way: the draws in its program that lead to the command to leave.
//

#ifndef MHFU_ASS_DB_WALK_CHOICES_H
#define MHFU_ASS_DB_WALK_CHOICES_H

#include <cstddef>
#include <cstdint>
#include <vector>

namespace game {
    // every draw of the programs is one of so many equal cases
    constexpr int cases_of_draw = 32;

    struct way_draw {
        std::uint32_t place; // in the program
        std::vector<int> cases; // of every branch, all of them together are cases_of_draw
        std::size_t taken;
    };

    struct way_choice {
        int area;
        std::uint32_t command; // its place in the program
        std::vector<way_draw> draws = {}; // the outer first, nothing where the program has no other way
    };
}

#endif //MHFU_ASS_DB_WALK_CHOICES_H
