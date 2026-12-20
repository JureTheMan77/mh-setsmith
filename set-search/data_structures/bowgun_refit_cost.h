//
// the steps that refit a bowgun from one state to another, in the order of the menu, without materials
//

#ifndef MHFU_SET_SEARCH_BOWGUN_REFIT_COST_H
#define MHFU_SET_SEARCH_BOWGUN_REFIT_COST_H
#include <cstdint>
#include <utility>
#include <vector>

#include "bowgun_refit_step.h"

namespace data_structures {
    class bowgun_refit_cost {
    private:
        //// these fields cannot be changed
        std::vector<bowgun_refit_step> steps;
        std::uint64_t price;
        ////
    public:
        explicit bowgun_refit_cost(std::vector<bowgun_refit_step> steps) : steps(std::move(steps)), price(0) {
            for (const bowgun_refit_step& step : this->steps) {
                price += step.get_price();
            }
        }

        [[nodiscard]] const std::vector<bowgun_refit_step>& get_steps() const {
            return steps;
        }

        [[nodiscard]] std::uint64_t get_price() const {
            return price;
        }
    };
} // data_structures

#endif //MHFU_SET_SEARCH_BOWGUN_REFIT_COST_H
