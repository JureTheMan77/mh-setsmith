//
// Created by jure on 1. 03. 26.
//

#ifndef MHFU_SET_SEARCH_SEARCH_RESULT_H
#define MHFU_SET_SEARCH_SEARCH_RESULT_H
#include <cstdint>
#include <utility>
#include <vector>

#include "../data_structures/armor_set.h"

namespace search_logic {
    class search_result {
    private:
        // the solutions, best first
        std::vector<data_structures::armor_set> sets;
        // how many armor sets the candidates make, most of them are cut and never built
        std::uint64_t search_space_size = 0;
        // false when the caller stopped the search before every unit of work was done
        bool complete = true;

    public:
        search_result(std::vector<data_structures::armor_set> sets, const std::uint64_t search_space_size, const bool complete = true)
            : sets(std::move(sets)), search_space_size(search_space_size), complete(complete) {
        }

        [[nodiscard]] std::uint64_t get_search_space_size() const {
            return search_space_size;
        }

        [[nodiscard]] const std::vector<data_structures::armor_set>& get_sets() const {
            return sets;
        }

        [[nodiscard]] bool is_complete() const {
            return complete;
        }
    };
} // search_logic

#endif //MHFU_SET_SEARCH_SEARCH_RESULT_H
