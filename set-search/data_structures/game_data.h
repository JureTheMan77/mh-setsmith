//
// everything the search reads from the database, loaded once
//

#ifndef MHFU_SET_SEARCH_GAME_DATA_H
#define MHFU_SET_SEARCH_GAME_DATA_H
#include <map>
#include <string>
#include <vector>

#include "armor_piece_record.h"
#include "decoration.h"
#include "skill_threshold.h"
#include "skill_with_thresholds.h"

namespace data_structures {
    class game_data {
    private:
        std::vector<armor_piece_record> armor_pieces;
        std::vector<decoration> decorations;
        std::map<int, skill_with_thresholds> skills;
        // every threshold of every skill, ordered by threshold id
        std::vector<skill_threshold> thresholds;

    public:
        game_data(std::vector<armor_piece_record> armor_pieces, std::vector<decoration> decorations, std::map<int, skill_with_thresholds> skills);

        // the names no threshold has, in the given order, compared without regard to case
        [[nodiscard]] std::vector<std::string> unknown_threshold_names(const std::vector<std::string>& names) const;
        // the names no armor piece has, in the given order, compared without regard to case
        [[nodiscard]] std::vector<std::string> unknown_piece_names(const std::vector<std::string>& names) const;
        // the names no decoration has, in the given order, compared without regard to case
        [[nodiscard]] std::vector<std::string> unknown_decoration_names(const std::vector<std::string>& names) const;
        // names of the skills with both a positive and a negative threshold among the names, ordered by skill id
        [[nodiscard]] std::vector<std::string> conflicting_threshold_names(const std::vector<std::string>& names) const;
        // every threshold with one of the names, ordered by threshold id
        [[nodiscard]] std::vector<skill_threshold> thresholds_of_names(const std::vector<std::string>& names) const;
        // names of the thresholds with a value above 0 that are not given, ordered by threshold id
        [[nodiscard]] std::vector<std::string> positive_thresholds_except(const std::vector<std::string>& names) const;
        // positive thresholds worth adding to the chosen ones: no chosen one, none at or below a chosen threshold of its skill and none of a skill chosen negative, ordered by threshold id
        // a threshold of in_groups is asked for too, it leaves out itself and the lower ones of its skill, a negative one nothing
        [[nodiscard]] std::vector<std::string> extra_candidates(const std::vector<std::string>& chosen, const std::vector<std::string>& in_groups = {}) const;

        [[nodiscard]] const std::vector<armor_piece_record>& get_armor_pieces() const {
            return armor_pieces;
        }

        [[nodiscard]] const std::vector<decoration>& get_decorations() const {
            return decorations;
        }

        [[nodiscard]] const std::map<int, skill_with_thresholds>& get_skills() const {
            return skills;
        }
    };
} // data_structures

#endif //MHFU_SET_SEARCH_GAME_DATA_H
