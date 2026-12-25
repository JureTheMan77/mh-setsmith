//
// The armor and decorations a hunter cannot get yet: neither owned, nor shown by the smithy, nor sold by the Felyne beside it.
//

#ifndef MHFU_APP_OUT_OF_REACH_H
#define MHFU_APP_OUT_OF_REACH_H

#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "loaded_game.h"
#include "search_logic/hunter_sex.h"
#include "smithy_recipe.h"
#include "user_data/owned_list.h"

namespace user_data {
    class out_of_reach {
    private:
        //// these fields cannot be changed
        std::vector<std::string> pieces;
        std::vector<std::string> decorations;
        ////

    public:
        out_of_reach(std::vector<std::string> pieces, std::vector<std::string> decorations) : pieces(std::move(pieces)), decorations(std::move(decorations)) {
        }

        // names, sorted
        [[nodiscard]] const std::vector<std::string>& get_pieces() const {
            return pieces;
        }

        [[nodiscard]] const std::vector<std::string>& get_decorations() const {
            return decorations;
        }
    };

    // Whether the smithy shows the recipe, as FUN_0885DF98 of the game decides it.
    // obtained holds every item the hunter has ever had, counts what is in the boxes now, level is the progress level.
    [[nodiscard]] bool is_shown(const smithy_recipe& recipe, const std::set<int>& obtained, const std::map<int, int>& counts, int level);

    // invalid_argument when the owned list has no progress
    [[nodiscard]] out_of_reach find_out_of_reach(const loaded_game& game, const owned_list& owned, search_logic::hunter_sex sex);
} // user_data

#endif //MHFU_APP_OUT_OF_REACH_H
