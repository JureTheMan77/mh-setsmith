//
// The names the search form offers, every list sorted by name
//

#ifndef MHFU_APP_FORM_CHOICES_H
#define MHFU_APP_FORM_CHOICES_H

#include <string>
#include <utility>
#include <vector>

#include "data_structures/skill_threshold.h"
#include "data_structures/weapon.h"
#include "loaded_game.h"
#include "name_group.h"
#include "skill_groups.h"

namespace user_data {
    // the names of the thresholds, sorted and without repeats
    [[nodiscard]] std::vector<std::string> sorted_names(const std::vector<data_structures::skill_threshold>& thresholds);

    class form_choices {
    private:
        // the positive thresholds, a search wants a skill and never a penalty
        std::vector<data_structures::skill_threshold> threshold_levels;
        // their names, sorted
        std::vector<std::string> thresholds;
        // their names per skill group
        std::vector<name_group> name_groups;
        std::vector<std::string> pieces;
        std::vector<std::string> decorations;
        std::vector<std::string> materials;
        std::vector<data_structures::weapon> weapons;
        std::vector<std::string> default_excluded_pieces;

    public:
        form_choices(std::vector<data_structures::skill_threshold> thresholds, std::vector<std::string> pieces, std::vector<std::string> decorations, std::vector<std::string> materials,
                     std::vector<data_structures::weapon> weapons, std::vector<std::string> default_excluded_pieces)
            : threshold_levels(std::move(thresholds)), thresholds(sorted_names(threshold_levels)), name_groups(threshold_groups(threshold_levels)), pieces(std::move(pieces)), decorations(std::move(decorations)), materials(std::move(materials)), weapons(std::move(weapons)),
              default_excluded_pieces(std::move(default_excluded_pieces)) {
        }

        [[nodiscard]] const std::vector<std::string>& get_thresholds() const {
            return thresholds;
        }

        [[nodiscard]] const std::vector<name_group>& get_name_groups() const {
            return name_groups;
        }

        [[nodiscard]] const std::vector<data_structures::skill_threshold>& get_threshold_levels() const {
            return threshold_levels;
        }

        [[nodiscard]] const std::vector<std::string>& get_pieces() const {
            return pieces;
        }

        [[nodiscard]] const std::vector<std::string>& get_decorations() const {
            return decorations;
        }

        [[nodiscard]] const std::vector<std::string>& get_materials() const {
            return materials;
        }

        [[nodiscard]] const std::vector<data_structures::weapon>& get_weapons() const {
            return weapons;
        }

        // the pieces a new search leaves out, a part of get_pieces()
        [[nodiscard]] const std::vector<std::string>& get_default_excluded_pieces() const {
            return default_excluded_pieces;
        }
    };

    [[nodiscard]] form_choices choices_of(const loaded_game& game);
} // user_data

#endif //MHFU_APP_FORM_CHOICES_H
