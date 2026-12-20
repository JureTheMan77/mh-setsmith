//
// one line of the list of saved searches
//

#ifndef MHFU_APP_SEARCH_SUMMARY_H
#define MHFU_APP_SEARCH_SUMMARY_H
#include <cstddef>
#include <string>
#include <utility>

#include "search_conditions.h"

namespace user_data {
    class search_summary {
    private:
        int id;
        std::string saved_at;
        std::string name;
        search_conditions conditions;
        std::size_t set_count;

    public:
        search_summary(const int id, std::string saved_at, std::string name, search_conditions conditions, const std::size_t set_count)
            : id(id), saved_at(std::move(saved_at)), name(std::move(name)), conditions(std::move(conditions)), set_count(set_count) {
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

        [[nodiscard]] std::string get_description() const {
            return conditions.describe();
        }

        [[nodiscard]] const search_conditions& get_conditions() const {
            return conditions;
        }

        [[nodiscard]] std::size_t get_set_count() const {
            return set_count;
        }
    };
} // user_data

#endif //MHFU_APP_SEARCH_SUMMARY_H
