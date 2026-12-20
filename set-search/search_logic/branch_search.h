//
// one branch of the condition as a condition of its own with the tables of its thresholds, the decorations are tried branch by branch
//

#ifndef MHFU_SET_SEARCH_BRANCH_SEARCH_H
#define MHFU_SET_SEARCH_BRANCH_SEARCH_H
#include <utility>

#include "condition_branches.h"
#include "search_tables.h"

namespace search_logic {
    class branch_search {
    private:
        condition_branches condition;
        search_tables tables;

    public:
        branch_search(condition_branches condition_arg, search_tables tables_arg) : condition(std::move(condition_arg)), tables(std::move(tables_arg)) {
        }

        [[nodiscard]] const condition_branches& get_condition() const {
            return condition;
        }

        [[nodiscard]] const search_tables& get_tables() const {
            return tables;
        }
    };
} // search_logic

#endif //MHFU_SET_SEARCH_BRANCH_SEARCH_H
