//
// what the smithy charges to refit a bowgun
//

#ifndef MHFU_SET_SEARCH_BOWGUN_REFIT_H
#define MHFU_SET_SEARCH_BOWGUN_REFIT_H

#include "bowgun_refit_cost.h"
#include "bowgun_state.h"
#include "weapon.h"

namespace data_structures {
    class bowgun_refit {
    public:
        // invalid_argument for a weapon that is no bowgun and for a state the game does not allow
        [[nodiscard]] static bowgun_refit_cost cost(const weapon& bowgun, const bowgun_state& from, const bowgun_state& to);

        // whether every attachment of the state belongs to the bowgun's class, invalid_argument for a weapon that is no bowgun
        [[nodiscard]] static bool fits(const weapon& bowgun, const bowgun_state& state);
    };
} // data_structures

#endif //MHFU_SET_SEARCH_BOWGUN_REFIT_H
