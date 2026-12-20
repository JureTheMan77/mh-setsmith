//
// the measure the sets are ranked by: the defence of the pieces plus what the Defense skill adds
//

#ifndef MHFU_SET_SEARCH_DEFENCE_RANKING_H
#define MHFU_SET_SEARCH_DEFENCE_RANKING_H
#include <vector>

#include "../data_structures/armor_piece.h"
#include "stat_altering_skills.h"

namespace search_logic {
    class defence_ranking {
    private:
        stat_altering_skills skills;
        std::vector<int> skill_ids;

    public:
        explicit defence_ranking(const stat_altering_skills& stat_altering_skills)
            : skills(stat_altering_skills), skill_ids{stat_altering_skills.get_defence_skill_id()} {
        }

        // the skills whose points the measure reads, in the order effect_for_points takes them
        [[nodiscard]] const std::vector<int>& get_skill_ids() const {
            return skill_ids;
        }

        [[nodiscard]] int piece_value(const data_structures::armor_piece& piece) const {
            return piece.get_defence();
        }

        // never falls when any of the points rise
        [[nodiscard]] int effect_for_points(const std::vector<int>& points) const {
            return skills.defence_effect_for_points(points.at(0));
        }

        [[nodiscard]] int max_effect() const {
            return skills.get_max_defence_bonus();
        }
    };
} // search_logic

#endif //MHFU_SET_SEARCH_DEFENCE_RANKING_H
