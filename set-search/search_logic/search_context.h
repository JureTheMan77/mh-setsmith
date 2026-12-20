//
// what stays the same during one search, built once and shared by every worker
//

#ifndef MHFU_SET_SEARCH_SEARCH_CONTEXT_H
#define MHFU_SET_SEARCH_SEARCH_CONTEXT_H
#include <map>
#include <utility>
#include <vector>

#include "branch_search.h"
#include "condition_branches.h"
#include "defence_ranking.h"
#include "stat_altering_skills.h"
#include "../data_structures/decoration.h"

namespace search_logic {
    class search_context {
    private:
        condition_branches condition;
        // every branch of the condition with its own tables, in the order of the branches
        std::vector<branch_search> branches;
        // the decorations that give points to a threshold of the branches and the hunter may make
        std::map<int, data_structures::decoration> decoration_lookup;
        stat_altering_skills skills;
        defence_ranking ranking;
        // per skill, the most points a decoration gives per slot, and the most one slot can take away
        std::map<int, double> points_per_slot_per_skill;
        std::map<int, double> negative_points_per_slot_per_skill;
        int weapon_decoration_slots;
        int max_negative_thresholds;

    public:
        search_context(condition_branches condition_arg, std::vector<branch_search> branches_arg, std::map<int, data_structures::decoration> decoration_lookup_arg,
                       stat_altering_skills skills_arg, std::map<int, double> points_per_slot_per_skill_arg, std::map<int, double> negative_points_per_slot_per_skill_arg,
                       const int weapon_decoration_slots_arg, const int max_negative_thresholds_arg)
            : condition(std::move(condition_arg)), branches(std::move(branches_arg)), decoration_lookup(std::move(decoration_lookup_arg)), skills(std::move(skills_arg)), ranking(skills),
              points_per_slot_per_skill(std::move(points_per_slot_per_skill_arg)), negative_points_per_slot_per_skill(std::move(negative_points_per_slot_per_skill_arg)),
              weapon_decoration_slots(weapon_decoration_slots_arg), max_negative_thresholds(max_negative_thresholds_arg) {
        }

        [[nodiscard]] const condition_branches& get_condition() const {
            return condition;
        }

        [[nodiscard]] const std::vector<branch_search>& get_branches() const {
            return branches;
        }

        [[nodiscard]] const std::map<int, data_structures::decoration>& get_decoration_lookup() const {
            return decoration_lookup;
        }

        [[nodiscard]] const stat_altering_skills& get_stat_altering_skills() const {
            return skills;
        }

        [[nodiscard]] const defence_ranking& get_ranking() const {
            return ranking;
        }

        [[nodiscard]] const std::map<int, double>& get_points_per_slot_per_skill() const {
            return points_per_slot_per_skill;
        }

        [[nodiscard]] const std::map<int, double>& get_negative_points_per_slot_per_skill() const {
            return negative_points_per_slot_per_skill;
        }

        [[nodiscard]] int get_weapon_decoration_slots() const {
            return weapon_decoration_slots;
        }

        [[nodiscard]] int get_max_negative_thresholds() const {
            return max_negative_thresholds;
        }
    };
} // search_logic

#endif //MHFU_SET_SEARCH_SEARCH_CONTEXT_H
