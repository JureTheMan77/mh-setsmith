//
// a saved search read against the current game data: its sets rebuilt where every piece and decoration is still there
//

#ifndef MHFU_APP_RESOLVED_SEARCH_H
#define MHFU_APP_RESOLVED_SEARCH_H
#include <optional>
#include <utility>
#include <vector>

#include "data_structures/armor_set.h"
#include "missing_name.h"
#include "saved_search.h"

namespace user_data {
    class resolved_search {
    private:
        saved_search search;
        // in the saved order, nothing where a piece or a decoration of the set is missing
        std::vector<std::optional<data_structures::armor_set>> sets;
        // in the order they first appear, each once
        std::vector<missing_name> missing;

    public:
        resolved_search(saved_search search, std::vector<std::optional<data_structures::armor_set>> sets, std::vector<missing_name> missing)
            : search(std::move(search)), sets(std::move(sets)), missing(std::move(missing)) {
        }

        [[nodiscard]] const saved_search& get_search() const {
            return search;
        }

        [[nodiscard]] const std::vector<std::optional<data_structures::armor_set>>& get_sets() const {
            return sets;
        }

        [[nodiscard]] const std::vector<missing_name>& get_missing() const {
            return missing;
        }
    };
} // user_data

#endif //MHFU_APP_RESOLVED_SEARCH_H
