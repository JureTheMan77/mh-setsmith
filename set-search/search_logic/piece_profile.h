//
// what the search needs to know of a piece before its defence: equal profiles can share one decoration search
//

#ifndef MHFU_SET_SEARCH_PIECE_PROFILE_H
#define MHFU_SET_SEARCH_PIECE_PROFILE_H
#include <compare>
#include <utility>
#include <vector>

namespace search_logic {
    class piece_profile {
    private:
        // points of the piece per desired threshold, in the order of the thresholds, signed
        std::vector<int> wanted_points;
        int decoration_slots = 0;
        bool torso_inc = false;
        // points of the piece per skill of the ranking, in the order the ranking gives, signed
        std::vector<int> ranking_points;

    public:
        piece_profile(std::vector<int> wanted_points_arg, const int decoration_slots_arg, const bool torso_inc_arg, std::vector<int> ranking_points_arg)
            : wanted_points(std::move(wanted_points_arg)), decoration_slots(decoration_slots_arg), torso_inc(torso_inc_arg), ranking_points(std::move(ranking_points_arg)) {
        }

        [[nodiscard]] const std::vector<int>& get_wanted_points() const {
            return wanted_points;
        }

        [[nodiscard]] int get_decoration_slots() const {
            return decoration_slots;
        }

        [[nodiscard]] bool has_torso_inc() const {
            return torso_inc;
        }

        [[nodiscard]] const std::vector<int>& get_ranking_points() const {
            return ranking_points;
        }

        friend auto operator<=>(const piece_profile&, const piece_profile&) = default;
        friend bool operator==(const piece_profile&, const piece_profile&) = default;
    };
} // search_logic

#endif //MHFU_SET_SEARCH_PIECE_PROFILE_H
