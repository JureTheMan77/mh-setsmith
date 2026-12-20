//
// one entry of the Improve Weapon menu of a bowgun
//

#ifndef MHFU_SET_SEARCH_BOWGUN_REFIT_ACTION_H
#define MHFU_SET_SEARCH_BOWGUN_REFIT_ACTION_H

namespace data_structures {
    enum class bowgun_refit_action {
        level_up,
        attach,
        remove // for the zoom scope the game calls it Attach Fixed Scope
    };
} // data_structures

#endif //MHFU_SET_SEARCH_BOWGUN_REFIT_ACTION_H
