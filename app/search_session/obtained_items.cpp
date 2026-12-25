#include "obtained_items.h"

#include <map>
#include <string>

std::optional<std::set<int>> user_data::obtained_items(const loaded_game& game, const owned_list& owned) {
    if (!owned.get_progress().has_value()) {
        return std::nullopt;
    }
    std::map<std::string, int> item_ids;
    for (const material_entry& material : game.get_materials()) {
        item_ids.emplace(material.get_name(), material.get_item_id());
    }
    std::set<int> obtained;
    // a name of older game data may be gone
    const auto add = [&](const std::string& name) {
        if (const auto item = item_ids.find(name); item != item_ids.end()) {
            obtained.insert(item->second);
        }
    };
    for (const std::string& name : owned.get_progress()->get_obtained()) {
        add(name);
    }
    for (const owned_material& material : owned.get_materials()) {
        if (material.get_count() > 0) {
            add(material.get_name());
        }
    }
    return obtained;
}
