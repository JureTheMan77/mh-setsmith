#include "out_of_reach.h"

#include <algorithm>
#include <iterator>
#include <optional>
#include <stdexcept>
#include <utility>

#include "common/felyne_quests.h"

namespace {
    std::vector<std::string> without(const std::set<std::string>& all, const std::set<std::string>& reachable) {
        std::vector<std::string> out;
        std::ranges::set_difference(all, reachable, std::back_inserter(out));
        return out;
    }
}

bool user_data::is_shown(const smithy_recipe& recipe, const std::set<int>& obtained, const std::map<int, int>& counts, const int level) {
    switch (recipe.get_rule()) {
        case smithy_rule::always: return true;
        case smithy_rule::last_quest: return level >= common::LAST_LEVEL;
        case smithy_rule::keys: break;
    }
    if (std::ranges::all_of(recipe.get_keys(), [&](const int item) { return obtained.contains(item); })) {
        return true;
    }
    return std::ranges::all_of(recipe.get_materials(), [&](const data_structures::material_amount& material) {
        const auto have = counts.find(material.get_item_id());
        return have != counts.end() && have->second >= material.get_amount();
    });
}

user_data::out_of_reach user_data::find_out_of_reach(const loaded_game& game, const owned_list& owned, const search_logic::hunter_sex sex) {
    if (!owned.get_progress().has_value()) {
        throw std::invalid_argument("nothing is known about the progress of the hunter");
    }
    const hunter_progress& progress = *owned.get_progress();
    std::map<std::string, int> item_ids;
    for (const material_entry& material : game.get_materials()) {
        item_ids.emplace(material.get_name(), material.get_item_id());
    }
    // a name of older game data may be gone
    std::set<int> obtained;
    for (const std::string& name : progress.get_obtained()) {
        if (const auto item = item_ids.find(name); item != item_ids.end()) {
            obtained.insert(item->second);
        }
    }
    std::map<int, int> counts;
    for (const owned_material& material : owned.get_materials()) {
        if (const auto item = item_ids.find(material.get_name()); item != item_ids.end() && material.get_count() > 0) {
            obtained.insert(item->second);
            counts.emplace(item->second, material.get_count());
        }
    }
    const auto smithy_shows = [&](const gear_ref& gear) {
        return std::ranges::any_of(game.get_smithy().recipes_of(gear), [&](const smithy_recipe& recipe) { return is_shown(recipe, obtained, counts, progress.get_level()); });
    };

    std::set<std::pair<int, std::string>> owned_pieces;
    for (const owned_armor& piece : owned.get_armor()) {
        owned_pieces.emplace(piece.get_type(), piece.get_name());
    }
    // a search leaves gear out by name, so one reachable piece keeps its name
    std::set<std::string> pieces;
    std::set<std::string> reachable_pieces;
    const int stage = common::felyne_stage(progress.get_level());
    for (const data_structures::armor_piece_record& record : game.get_data().get_armor_pieces()) {
        const data_structures::armor_piece& piece = *record.get_piece();
        pieces.insert(piece.get_name());
        const std::optional<int> sold = game.felyne_stage_of(piece.get_id(), sex == search_logic::hunter_sex::female);
        if (owned_pieces.contains({std::to_underlying(piece.get_type()) + 1, piece.get_name()}) || (sold && *sold <= stage) || smithy_shows({gear_kind::piece, piece.get_id()})) {
            reachable_pieces.insert(piece.get_name());
        }
    }
    std::set<std::string> decorations;
    std::set<std::string> reachable_decorations;
    for (const owned_decoration& decoration : owned.get_decorations()) {
        if (decoration.get_in_box() + decoration.get_attached() > 0) {
            reachable_decorations.insert(decoration.get_name());
        }
    }
    for (const auto& [id, decoration] : game.get_decoration_lookup()) {
        decorations.insert(decoration.get_name());
        if (smithy_shows({gear_kind::decoration, id})) {
            reachable_decorations.insert(decoration.get_name());
        }
    }
    return {without(pieces, reachable_pieces), without(decorations, reachable_decorations)};
}
