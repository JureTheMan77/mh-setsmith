#include "skill_look.h"

#include <algorithm>

namespace user_data {
    std::map<std::string, skill_look> skill_looks_of(const loaded_game& game) {
        // every decoration of a skill has the same colour in the game, so the first one stands for all
        std::map<int, int> colours;
        for (const data_structures::decoration& decoration : game.get_data().get_decorations()) {
            for (const auto& [skill, points] : decoration.get_skills_with_points()) {
                const std::optional<int> colour = game.decoration_colour_of(decoration.get_id());
                if (points > 0 && colour.has_value()) {
                    colours.try_emplace(skill, *colour);
                }
            }
        }
        std::map<int, int> rarities;
        for (const data_structures::armor_piece_record& record : game.get_data().get_armor_pieces()) {
            for (const auto& [skill, points] : record.get_piece()->get_skills_with_points()) {
                if (points > 0) {
                    int& lowest = rarities.try_emplace(skill, record.get_rarity()).first->second;
                    lowest = std::min(lowest, record.get_rarity());
                }
            }
        }
        std::map<std::string, skill_look> looks;
        for (const auto& [id, skill] : game.get_data().get_skills()) {
            const auto colour = colours.find(id);
            const auto rarity = rarities.find(id);
            for (const data_structures::skill_threshold& threshold : *skill.get_skill_thresholds()) {
                if (threshold.get_value() > 0) {
                    looks.try_emplace(threshold.get_name(), colour != colours.end() ? std::optional(colour->second) : std::nullopt, rarity != rarities.end() ? rarity->second : 0);
                }
            }
        }
        return looks;
    }
} // user_data
