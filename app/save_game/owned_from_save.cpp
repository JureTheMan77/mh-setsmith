#include "owned_from_save.h"

#include <algorithm>
#include <map>
#include <set>
#include <stdexcept>

#include "common/felyne_quests.h"
#include "save_error.h"

namespace {
    constexpr int leggings_kind = 0;
    constexpr int last_armor_kind = 4;
    constexpr int blade_kind = 5;
    constexpr int ranged_kind = 6;
    constexpr int leggings_type = 5;

    // the upgrade order of bowgun copies: stage first, then the attachments
    int bowgun_rank(const int field4) {
        return (field4 & 0xF) << 8 | field4;
    }
}

data_structures::bowgun_state save_game::bowgun_state_of(const int field4, const data_structures::weapon_class weapon_class) {
    using data_structures::bowgun_attachment;
    std::set<bowgun_attachment> attachments;
    if ((field4 & 0x10) != 0) {
        attachments.insert(bowgun_attachment::silencer);
    }
    if ((field4 & 0x20) != 0) {
        attachments.insert(weapon_class == data_structures::weapon_class::light_bowgun ? bowgun_attachment::long_barrel : bowgun_attachment::power_barrel);
    }
    if ((field4 & 0x40) != 0) {
        attachments.insert(bowgun_attachment::zoom_scope);
    }
    if ((field4 & 0x80) != 0) {
        attachments.insert(bowgun_attachment::shield);
    }
    try {
        return {field4 & 0xF, std::move(attachments)};
    }
    catch (const std::invalid_argument&) {
        throw save_error(save_error::reason::damaged);
    }
}

user_data::owned_list save_game::owned_from(const hunter_block& hunter, const user_data::loaded_game& game) {
    if (hunter.get_level() > common::LAST_LEVEL) {
        throw save_error(save_error::reason::damaged);
    }
    std::set<int> materials;
    std::vector<std::string> obtained;
    for (const user_data::material_entry& material : game.get_materials()) {
        materials.insert(material.get_item_id());
        if (hunter.has_obtained(material.get_item_id())) {
            obtained.push_back(material.get_name());
        }
    }
    std::set<std::string> decorations;
    for (const auto& [id, decoration] : game.get_decoration_lookup()) {
        decorations.insert(decoration.get_name());
    }
    std::map<int, std::string> piece_names;
    for (const data_structures::armor_piece_record& record : game.get_data().get_armor_pieces()) {
        piece_names.emplace(record.get_piece()->get_id(), record.get_piece()->get_name());
    }

    std::map<std::string, int> material_counts;
    std::map<std::string, std::pair<int, int>> decoration_counts; // in box, attached
    for (const auto* items : {&hunter.get_item_box(), &hunter.get_pouch()}) {
        for (const auto& [item, count] : *items) {
            const std::optional<std::string> name = game.item_name(item);
            if (!name) {
                continue;
            }
            if (materials.contains(item)) {
                material_counts[*name] += count;
            }
            else if (decorations.contains(*name)) {
                decoration_counts[*name].first += count;
            }
        }
    }

    std::map<int, std::pair<int, int>> armor_levels; // piece id -> type, highest level
    std::map<int, int> weapon_fields; // weapon id -> +4 of the best copy
    for (const box_entry& entry : hunter.get_equipment()) {
        for (const int item : entry.get_decorations()) {
            if (const std::optional<std::string> name = game.item_name(item); name && decorations.contains(*name)) {
                decoration_counts[*name].second++;
            }
        }
        if (entry.get_kind() >= leggings_kind && entry.get_kind() <= last_armor_kind) {
            const int type = entry.get_kind() == leggings_kind ? leggings_type : entry.get_kind();
            const std::optional<int> piece = game.piece_of_game_index(type, entry.get_id() - 1);
            if (!piece || !piece_names.contains(*piece)) {
                throw save_error(save_error::reason::unknown_equipment);
            }
            auto [level, added] = armor_levels.try_emplace(*piece, type, entry.get_field4());
            level->second.second = std::max(level->second.second, entry.get_field4());
        }
        else if (entry.get_kind() == blade_kind || entry.get_kind() == ranged_kind) {
            const std::optional<int> weapon = game.weapon_of_game_index(entry.get_kind() == ranged_kind, entry.get_id());
            if (!weapon) {
                throw save_error(save_error::reason::unknown_equipment);
            }
            auto [field, added] = weapon_fields.try_emplace(*weapon, entry.get_field4());
            if (bowgun_rank(entry.get_field4()) > bowgun_rank(field->second)) {
                field->second = entry.get_field4();
            }
        }
        else {
            throw save_error(save_error::reason::unknown_equipment);
        }
    }

    std::vector<user_data::owned_material> owned_materials;
    for (const auto& [name, count] : material_counts) {
        owned_materials.emplace_back(name, count);
    }
    std::vector<user_data::owned_decoration> owned_decorations;
    for (const auto& [name, counts] : decoration_counts) {
        owned_decorations.emplace_back(name, counts.first, counts.second);
    }
    std::vector<user_data::owned_armor> owned_armor;
    for (const auto& [piece, level] : armor_levels) {
        owned_armor.emplace_back(level.first, piece_names.at(piece), level.second);
    }
    std::ranges::sort(owned_armor, {}, [](const user_data::owned_armor& piece) { return std::make_pair(piece.get_name(), piece.get_type()); });
    std::vector<user_data::owned_weapon> owned_weapons;
    for (const auto& [id, field] : weapon_fields) {
        const data_structures::weapon* weapon = nullptr;
        for (const data_structures::weapon& candidate : game.get_weapons().get_weapons()) {
            if (candidate.get_id() == id) {
                weapon = &candidate;
            }
        }
        if (weapon == nullptr) {
            throw save_error(save_error::reason::unknown_equipment);
        }
        std::optional<data_structures::bowgun_state> bowgun;
        if (data_structures::is_bowgun(weapon->get_class())) {
            bowgun = bowgun_state_of(field, weapon->get_class());
        }
        owned_weapons.emplace_back(weapon->is_ranged(), weapon->get_name(), std::move(bowgun));
    }
    std::ranges::sort(owned_weapons, {}, [](const user_data::owned_weapon& weapon) { return std::make_pair(weapon.get_name(), weapon.is_ranged()); });
    return {std::move(owned_materials), std::move(owned_decorations), std::move(owned_armor), std::move(owned_weapons), hunter.get_money(), hunter.get_sex(),
            user_data::hunter_progress(std::move(obtained), hunter.get_level(), hunter.get_cleared())};
}
