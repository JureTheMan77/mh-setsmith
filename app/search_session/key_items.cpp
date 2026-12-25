#include "key_items.h"

#include <algorithm>
#include <optional>
#include <variant>

#include "user_data/weapon_path.h"

namespace {
    using user_data::gear_kind;
    using user_data::gear_ref;

    // the gear whose recipe the row pays for, nothing when no recipe is used
    std::optional<gear_ref> forged_gear(const user_data::cost_row& row) {
        switch (row.get_kind()) {
            case user_data::cost_row_kind::piece: return gear_ref(gear_kind::piece, row.get_id());
            case user_data::cost_row_kind::decoration: return gear_ref(gear_kind::decoration, row.get_id());
            case user_data::cost_row_kind::weapon: break;
        }
        if (!row.get_chosen()) {
            return std::nullopt;
        }
        const auto& path = std::get<user_data::weapon_path>(row.get_options().at(*row.get_chosen()).get_way());
        if (path.get_start() != data_structures::step_kind::forge && path.get_start() != data_structures::step_kind::ticket) {
            return std::nullopt;
        }
        return gear_ref(gear_kind::weapon, path.get_chain().at(path.get_start_index()));
    }

    std::optional<data_structures::weapon_draw> draw_paid_for(const user_data::cost_row& row, const data_structures::weapon_tree& weapons) {
        if (row.get_kind() != user_data::cost_row_kind::weapon || !row.get_chosen()) {
            return std::nullopt;
        }
        const auto& path = std::get<user_data::weapon_path>(row.get_options().at(*row.get_chosen()).get_way());
        return path.get_start() == data_structures::step_kind::draw ? weapons.draw_of(path.get_chain().at(path.get_start_index())) : std::nullopt;
    }
}

std::set<int> user_data::key_items_of(const cost_row& row, const smithy_book& smithy, const data_structures::weapon_tree& weapons) {
    if (const std::optional<data_structures::weapon_draw> draw = draw_paid_for(row, weapons)) {
        return {draw->get_stone().get_item_id()};
    }
    const std::optional<gear_ref> gear = forged_gear(row);
    if (!gear) {
        return {};
    }
    std::set<int> needed;
    for (const material_need& material : row.get_materials()) {
        needed.insert(material.get_item_id());
    }
    std::set<int> keys;
    for (const smithy_recipe& recipe : smithy.recipes_of(*gear)) {
        // the other recipes of the gear have materials the row does not
        if (std::ranges::all_of(recipe.get_materials(), [&needed](const data_structures::material_amount& material) { return needed.contains(material.get_item_id()); })) {
            keys.insert(recipe.get_keys().begin(), recipe.get_keys().end());
        }
    }
    return keys;
}
