//
// how a weapon on a path is obtained
//

#ifndef MHFU_SET_SEARCH_STEP_KIND_H
#define MHFU_SET_SEARCH_STEP_KIND_H

namespace data_structures {
    enum class step_kind {
        owned,   // the player already has it
        forge,   // forged from materials
        ticket,  // forged with the recipe that takes a ticket
        upgrade, // upgraded from the weapon before it
        felyne,  // bought from the Felyne beside the smithy for the full price
        draw     // one of the weapons the smithy gives for a stone by chance
    };
} // data_structures

#endif //MHFU_SET_SEARCH_STEP_KIND_H
