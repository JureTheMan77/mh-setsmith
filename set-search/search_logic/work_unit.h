//
// one unit of work: the five slots of the search, two of them pinned to a single group of pieces
//

#ifndef MHFU_SET_SEARCH_WORK_UNIT_H
#define MHFU_SET_SEARCH_WORK_UNIT_H
#include <cstddef>

#include "piece_range.h"

namespace search_logic {
    class work_unit {
    public:
        static constexpr size_t slot_count = 5;

    private:
        //// these fields cannot be changed
        // named and not an array, so that the loops of the search stay in the order the armor set constructor
        // takes them and the compiler keeps seeing the outer four groups as fixed inside the innermost loop
        piece_range helmets;
        piece_range plates;
        piece_range gauntlets;
        piece_range waists;
        piece_range leggings;
        ////

    public:
        work_unit(const piece_range& helmets, const piece_range& plates, const piece_range& gauntlets, const piece_range& waists, const piece_range& leggings)
            : helmets(helmets), plates(plates), gauntlets(gauntlets), waists(waists), leggings(leggings) {
        }

        [[nodiscard]] const piece_range& get_helmets() const {
            return helmets;
        }

        [[nodiscard]] const piece_range& get_plates() const {
            return plates;
        }

        [[nodiscard]] const piece_range& get_gauntlets() const {
            return gauntlets;
        }

        [[nodiscard]] const piece_range& get_waists() const {
            return waists;
        }

        [[nodiscard]] const piece_range& get_leggings() const {
            return leggings;
        }
    };
} // search_logic

#endif //MHFU_SET_SEARCH_WORK_UNIT_H
