//
// The text of solutions.txt, made from the sets of a search
//

#ifndef MHFU_SET_SEARCH_RESULT_TEXT_H
#define MHFU_SET_SEARCH_RESULT_TEXT_H

#include <string>
#include <vector>

#include "../data_structures/armor_set.h"
#include "../data_structures/game_data.h"

namespace search_logic {
    // every set as solutions.txt prints it, in the order given
    [[nodiscard]] std::vector<std::string> set_texts(const std::vector<data_structures::armor_set>& sets, const data_structures::game_data& data);

    // the STATISTICS lines of solutions.txt: points per skill over all sets without Torso Inc, highest first
    [[nodiscard]] std::vector<std::string> skill_point_lines(const std::vector<data_structures::armor_set>& sets, const data_structures::game_data& data);
} // search_logic

#endif //MHFU_SET_SEARCH_RESULT_TEXT_H
