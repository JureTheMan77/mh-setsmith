#include "form_choices.h"

#include <algorithm>

namespace user_data {
    namespace {
        std::vector<std::string> sorted_unique(std::vector<std::string> names) {
            std::ranges::sort(names);
            names.erase(std::unique(names.begin(), names.end()), names.end());
            return names;
        }
    }

    std::vector<std::string> sorted_names(const std::vector<data_structures::skill_threshold>& thresholds) {
        std::vector<std::string> names;
        for (const data_structures::skill_threshold& threshold : thresholds) {
            names.push_back(threshold.get_name());
        }
        return sorted_unique(std::move(names));
    }

    form_choices choices_of(const loaded_game& game) {
        std::vector<std::string> pieces;
        for (const data_structures::armor_piece_record& record : game.get_data().get_armor_pieces()) {
            pieces.push_back(record.get_piece()->get_name());
        }
        std::vector<std::string> decorations;
        for (const data_structures::decoration& decoration : game.get_data().get_decorations()) {
            decorations.push_back(decoration.get_name());
        }
        std::vector<data_structures::weapon> weapons = game.get_weapons().get_weapons();
        std::ranges::stable_sort(weapons, {}, &data_structures::weapon::get_name);
        const data_structures::game_data& data = game.get_data();
        return {data.thresholds_of_names(data.positive_thresholds_except({})), sorted_unique(std::move(pieces)), sorted_unique(std::move(decorations)),
                game.get_recipes().material_names(), std::move(weapons), sorted_unique(game.get_default_excluded_pieces())};
    }
} // user_data
