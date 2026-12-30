//
// What a search of the reference found of one kind.
//

#ifndef MHFU_APP_REFERENCE_HITS_H
#define MHFU_APP_REFERENCE_HITS_H

#include <utility>
#include <vector>

#include "reference_entry.h"

namespace user_data {
    class reference_hits {
    private:
        //// these fields cannot be changed
        reference_kind kind;
        std::vector<const reference_entry*> entries; // of the catalog
        ////

    public:
        reference_hits(const reference_kind kind, std::vector<const reference_entry*> entries) : kind(kind), entries(std::move(entries)) {
        }

        [[nodiscard]] reference_kind get_kind() const {
            return kind;
        }

        // in the order of the game, never empty, good as long as the catalog
        [[nodiscard]] const std::vector<const reference_entry*>& get_entries() const {
            return entries;
        }
    };
} // user_data

#endif //MHFU_APP_REFERENCE_HITS_H
