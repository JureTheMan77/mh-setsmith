//
// the candidates of all five slots, held by armor piece type instead of by loop order
//

#ifndef MHFU_SET_SEARCH_PIECE_POOL_H
#define MHFU_SET_SEARCH_PIECE_POOL_H
#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "piece_range.h"
#include "work_unit.h"
#include "../data_structures/armor_piece_type.h"

namespace search_logic {
    class piece_pool {
    public:
        using group_list = piece_range::group_list;

    private:
        //// these fields cannot be changed
        // indexed by the armor piece type
        std::array<group_list, work_unit::slot_count> candidates;
        // the two types with the most groups, their pairs are the units of work
        std::array<data_structures::armor_piece_type, 2> outer_types;
        ////

        // which two types carry the most groups, ties broken by the type itself so two runs agree
        void choose_outer_types();

    public:
        piece_pool(group_list helmets, group_list plates, group_list gauntlets, group_list waists, group_list leggings);

        [[nodiscard]] const group_list& of(data_structures::armor_piece_type type) const {
            return candidates.at(static_cast<size_t>(type));
        }

        [[nodiscard]] size_t work_unit_count() const;

        [[nodiscard]] work_unit unit_at(size_t index) const;

        // the number of armor sets of the pieces, not of the groups
        [[nodiscard]] std::uint64_t search_space_size() const;

        // how the work came out split, so a run says it and the choice can be checked
        [[nodiscard]] std::string describe_work(size_t worker_count) const;
    };
} // search_logic

#endif //MHFU_SET_SEARCH_PIECE_POOL_H
