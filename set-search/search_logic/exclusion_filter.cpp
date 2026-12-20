//
// leaves out of the game data what the hunter excluded
//

#include "exclusion_filter.h"

#include <set>
#include <string>
#include <vector>

#include "common/string_tools.h"

namespace search_logic {
    namespace {
        std::set<std::string> folded(const std::vector<std::string>& names) {
            std::set<std::string> out;
            for (const std::string& name : names) {
                out.insert(util::string_tools::fold_case(name));
            }
            return out;
        }
    }

    data_structures::game_data apply_exclusions(const data_structures::game_data& data, const data_structures::recipe_book& recipes, const data_structures::exclusions& excluded) {
        const std::set<std::string> piece_names = folded(excluded.get_piece_names());
        const std::set<std::string> decoration_names = folded(excluded.get_decoration_names());
        const std::set<int> materials = recipes.item_ids_of_names(excluded.get_material_names());

        std::vector<data_structures::armor_piece_record> pieces;
        for (const data_structures::armor_piece_record& record : data.get_armor_pieces()) {
            const bool in_rarity = record.get_rarity() >= excluded.get_min_rarity() && record.get_rarity() <= excluded.get_max_rarity();
            if (in_rarity && !piece_names.contains(util::string_tools::fold_case(record.get_piece()->get_name()))
                && !recipes.piece_needs_one_of(record.get_piece()->get_id(), materials)) {
                pieces.push_back(record);
            }
        }
        std::vector<data_structures::decoration> decorations;
        for (const data_structures::decoration& jewel : data.get_decorations()) {
            if (!decoration_names.contains(util::string_tools::fold_case(jewel.get_name()))
                && !recipes.decoration_needs_one_of(jewel.get_id(), materials)) {
                decorations.push_back(jewel);
            }
        }
        return {std::move(pieces), std::move(decorations), data.get_skills()};
    }
} // search_logic
