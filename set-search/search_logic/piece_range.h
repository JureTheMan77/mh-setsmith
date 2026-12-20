//
// a view over the candidates of one slot, either all of them or the single one a unit of work pins
//

#ifndef MHFU_SET_SEARCH_PIECE_RANGE_H
#define MHFU_SET_SEARCH_PIECE_RANGE_H
#include <cstddef>
#include <memory>
#include <stdexcept>
#include <vector>

#include "piece_group.h"

namespace search_logic {
    class piece_range {
    public:
        using group_list = std::vector<piece_group>;
        using iterator = group_list::const_iterator;

    private:
        iterator first;
        iterator last;

        piece_range(const iterator first, const iterator last)
            : first(first), last(last) {
        }

    public:
        static piece_range whole(const group_list& candidates) {
            return piece_range(candidates.begin(), candidates.end());
        }

        static piece_range single(const group_list& candidates, const size_t index) {
            if (index >= candidates.size()) {
                throw std::out_of_range("There is no group with this number");
            }
            return piece_range(candidates.begin() + static_cast<long>(index), candidates.begin() + static_cast<long>(index) + 1);
        }

        [[nodiscard]] iterator begin() const {
            return first;
        }

        [[nodiscard]] iterator end() const {
            return last;
        }

        [[nodiscard]] size_t size() const {
            return static_cast<size_t>(last - first);
        }
    };
} // search_logic

#endif //MHFU_SET_SEARCH_PIECE_RANGE_H
