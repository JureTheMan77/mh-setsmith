//
// Created for the flattened lookup tables of the inner search
//

#ifndef MHFU_SET_SEARCH_SEARCH_TABLES_H
#define MHFU_SET_SEARCH_SEARCH_TABLES_H
#include <utility>
#include <vector>

namespace search_logic {
    /**
     * the decorations and their skill points flattened into dense arrays
     * the inner search only works with indices, so it needs no map lookups and no map copies
     * the tables hold plain values, so they are tied to the lifetime of nothing
     */
    class search_tables {
    private:
        //// these fields cannot be changed
        // decoration index -> decoration id, which is all the search needs once the tables are built
        std::vector<int> decoration_ids;
        // decoration index -> slot size
        std::vector<int> slot_sizes;
        // [desired threshold index][decoration index] -> skill points of that threshold's skill
        std::vector<std::vector<int>> contributions;
        ////
    public:
        search_tables(std::vector<int> decoration_ids, std::vector<int> slot_sizes, std::vector<std::vector<int>> contributions)
            : decoration_ids(std::move(decoration_ids)), slot_sizes(std::move(slot_sizes)), contributions(std::move(contributions)) {
        }

        [[nodiscard]] const std::vector<int>& get_decoration_ids() const {
            return decoration_ids;
        }

        [[nodiscard]] const std::vector<int>& get_slot_sizes() const {
            return slot_sizes;
        }

        [[nodiscard]] const std::vector<std::vector<int>>& get_contributions() const {
            return contributions;
        }
    };
} // search_logic

#endif //MHFU_SET_SEARCH_SEARCH_TABLES_H
