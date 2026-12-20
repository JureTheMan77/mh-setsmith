//
// a search as the player saved it: when, what it asked for and the sets it found, best first
//

#ifndef MHFU_APP_SAVED_SEARCH_H
#define MHFU_APP_SAVED_SEARCH_H
#include <string>
#include <utility>
#include <vector>

#include "saved_set.h"
#include "search_conditions.h"

namespace user_data {
    class saved_search {
    private:
        int id;
        // ISO 8601 in UTC, given by the caller
        std::string saved_at;
        // the player's own, not unique
        std::string name;
        search_conditions conditions;
        std::vector<saved_set> sets;

    public:
        saved_search(const int id, std::string saved_at, std::string name, search_conditions conditions, std::vector<saved_set> sets)
            : id(id), saved_at(std::move(saved_at)), name(std::move(name)), conditions(std::move(conditions)), sets(std::move(sets)) {
        }

        [[nodiscard]] int get_id() const {
            return id;
        }

        [[nodiscard]] const std::string& get_saved_at() const {
            return saved_at;
        }

        [[nodiscard]] const std::string& get_name() const {
            return name;
        }

        [[nodiscard]] const search_conditions& get_conditions() const {
            return conditions;
        }

        [[nodiscard]] const std::vector<saved_set>& get_sets() const {
            return sets;
        }
    };
} // user_data

#endif //MHFU_APP_SAVED_SEARCH_H
