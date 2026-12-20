//
// the candidates of one type that share a profile, by defence from the highest
//

#ifndef MHFU_SET_SEARCH_PIECE_GROUP_H
#define MHFU_SET_SEARCH_PIECE_GROUP_H
#include <memory>
#include <stdexcept>
#include <utility>
#include <vector>

#include "../data_structures/armor_piece.h"
#include "piece_profile.h"

namespace search_logic {
    class piece_group {
    private:
        piece_profile profile;
        // never empty, by defence from the highest, by id on equal defence
        std::vector<std::shared_ptr<const data_structures::armor_piece>> members;

    public:
        piece_group(piece_profile profile_arg, std::vector<std::shared_ptr<const data_structures::armor_piece>> members_arg)
            : profile(std::move(profile_arg)), members(std::move(members_arg)) {
            if (members.empty()) {
                throw std::invalid_argument("A piece group needs at least one piece.");
            }
        }

        [[nodiscard]] const piece_profile& get_profile() const {
            return profile;
        }

        [[nodiscard]] const std::vector<std::shared_ptr<const data_structures::armor_piece>>& get_members() const {
            return members;
        }

        // the defence of the strongest member, which is what the group can give at most
        [[nodiscard]] int get_best_defence() const {
            return members.front()->get_defence();
        }
    };
} // search_logic

#endif //MHFU_SET_SEARCH_PIECE_GROUP_H
