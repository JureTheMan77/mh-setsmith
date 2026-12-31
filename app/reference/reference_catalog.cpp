#include "reference_catalog.h"

#include <algorithm>
#include <limits>
#include <memory>
#include <string>
#include <tuple>

#include "common/string_tools.h"

namespace {
    using data_structures::step_kind;
    using user_data::gear_kind;
    using user_data::gear_ref;
    using user_data::material_use;
    using user_data::reference_entry;
    using user_data::reference_kind;
    using user_data::reference_subject;

    // what the game does not number comes last
    constexpr long LAST = std::numeric_limits<long>::max();

    // gear of one kind by name
    template <typename Things, typename Name>
    std::vector<int> ids_by_name(const Things& things, const Name& name_and_id) {
        std::vector<std::pair<std::string, int>> named;
        std::ranges::transform(things, std::back_inserter(named), name_and_id);
        std::ranges::sort(named);
        std::vector<int> out;
        std::ranges::transform(named, std::back_inserter(out), &std::pair<std::string, int>::second);
        return out;
    }
}

user_data::reference_catalog::reference_catalog(const loaded_game& game, const reference_book& book) {
    const std::vector<data_structures::decoration>& decorations = game.get_data().get_decorations();
    std::vector<std::pair<long, reference_entry>> numbered;
    for (const data_structures::decoration& decoration : decorations) {
        const std::optional<int> item = game.find_item(decoration.get_name());
        if (item) {
            decorations_by_item.emplace(*item, decoration.get_id());
        }
        numbered.emplace_back(item ? *item : LAST, reference_entry({reference_kind::decoration, decoration.get_id()}, decoration.get_name()));
    }
    add_list(reference_kind::decoration, std::move(numbered));

    numbered.clear();
    for (const auto& [item, name] : game.get_item_names()) {
        // the game describes every item but its fillers
        if (!decorations_by_item.contains(item) && !game.get_descriptions().of_item(item).empty()) {
            numbered.emplace_back(item, reference_entry({reference_kind::material, item}, name));
        }
    }
    add_list(reference_kind::material, std::move(numbered));

    numbered.clear();
    for (const data_structures::armor_piece_record& record : game.get_data().get_armor_pieces()) {
        const data_structures::armor_piece& piece = *record.get_piece();
        numbered.emplace_back(game.piece_order(piece.get_id()).value_or(LAST), reference_entry({reference_kind::armor, piece.get_id()}, piece.get_name()));
    }
    add_list(reference_kind::armor, std::move(numbered));

    numbered.clear();
    const std::vector<data_structures::weapon>& weapons = game.get_weapons().get_weapons();
    for (const data_structures::weapon& weapon : weapons) {
        numbered.emplace_back(game.weapon_order(weapon.get_id()).value_or(LAST), reference_entry({reference_kind::weapon, weapon.get_id()}, weapon.get_name()));
    }
    add_list(reference_kind::weapon, std::move(numbered));

    std::vector<std::pair<std::tuple<quest_section, int, int>, reference_entry>> quests;
    for (const auto& [id, page] : book.get_quests()) {
        const quest_sign& sign = page.get_sign();
        quests.emplace_back(std::tuple(sign.get_section(), sign.get_stars(), id), reference_entry({reference_kind::quest, id}, page.get_texts().get_name(), sign.get_rank()));
    }
    std::ranges::sort(quests, {}, &decltype(quests)::value_type::first);
    numbered.clear();
    for (auto& [place, entry] : quests) {
        numbered.emplace_back(static_cast<long>(numbered.size()), std::move(entry));
    }
    add_list(reference_kind::quest, std::move(numbered));

    for (const reference_kind kind : {reference_kind::large_monster, reference_kind::small_monster}) {
        std::vector<reference_entry> named;
        for (const auto& [id, page] : book.get_creatures()) {
            if (book.subject_of_creature(id).get_kind() == kind) {
                named.emplace_back(reference_subject(kind, id), page.get_name());
            }
        }
        add_named(kind, std::move(named));
    }

    std::vector<reference_entry> zones;
    for (const auto& [id, page] : book.get_zones()) {
        zones.emplace_back(reference_subject(reference_kind::zone, id), page.get_name());
    }
    add_named(reference_kind::zone, std::move(zones));

    numbered.clear();
    for (const vendor seller : VENDORS) {
        numbered.emplace_back(static_cast<long>(seller), reference_entry({reference_kind::vendor, static_cast<int>(seller)}, std::string(vendor_name(seller))));
    }
    add_list(reference_kind::vendor, std::move(numbered));

    ranked = {reference_kind::quest, reference_kind::large_monster, reference_kind::small_monster, reference_kind::zone};
    for (const reference_kind kind : {reference_kind::material, reference_kind::decoration}) {
        if (std::ranges::any_of(entries(kind), [&](const reference_entry& entry) { return std::ranges::any_of(book.sources_of(*item_of(entry.get_subject())), [](const material_source& source) { return source.get_rank().has_value(); }); })) {
            ranked.insert(kind);
        }
    }

    for (const int weapon : ids_by_name(weapons, [](const data_structures::weapon& one) { return std::pair(one.get_name(), one.get_id()); })) {
        add_uses(game, {gear_kind::weapon, weapon});
        if (const std::optional<weapon_upgrade_recipe>& upgrade = game.get_smithy().upgrade_to(weapon)) {
            for (const int from : upgrade->get_from()) {
                upgrades[from].push_back(weapon);
            }
        }
    }
    for (const int piece : ids_by_name(game.get_data().get_armor_pieces(), [](const data_structures::armor_piece_record& one) {
             return std::pair(one.get_piece()->get_name(), one.get_piece()->get_id());
         })) {
        add_uses(game, {gear_kind::piece, piece});
    }
    for (const int decoration : ids_by_name(decorations, [](const data_structures::decoration& one) { return std::pair(one.get_name(), one.get_id()); })) {
        add_uses(game, {gear_kind::decoration, decoration});
    }
}

void user_data::reference_catalog::add_list(const reference_kind kind, std::vector<std::pair<long, reference_entry>> numbered) {
    std::ranges::stable_sort(numbered, {}, &std::pair<long, reference_entry>::first);
    std::vector<reference_entry>& list = lists.at(static_cast<std::size_t>(kind));
    list.reserve(numbered.size());
    for (auto& [order, entry] : numbered) {
        known.insert(entry.get_subject());
        list.push_back(std::move(entry));
    }
}

void user_data::reference_catalog::add_named(const reference_kind kind, std::vector<reference_entry> named) {
    std::ranges::sort(named, {}, &reference_entry::get_folded_name);
    std::vector<std::pair<long, reference_entry>> numbered;
    for (reference_entry& entry : named) {
        numbered.emplace_back(static_cast<long>(numbered.size()), std::move(entry));
    }
    add_list(kind, std::move(numbered));
}

void user_data::reference_catalog::add_uses(const loaded_game& game, const gear_ref& gear) {
    const auto add = [&](const step_kind way, const std::vector<data_structures::material_amount>& materials) {
        for (const data_structures::material_amount& material : materials) {
            std::vector<material_use>& known_uses = uses[material.get_item_id()];
            const material_use use(gear, way, material.get_amount());
            // two recipes of one gear may take the same
            if (!std::ranges::contains(known_uses, use)) {
                known_uses.push_back(use);
            }
        }
    };
    for (const smithy_recipe& recipe : game.get_smithy().recipes_of(gear)) {
        add(recipe.get_kind(), recipe.get_materials());
    }
    if (gear.get_kind() != gear_kind::weapon) {
        return;
    }
    if (const std::optional<weapon_upgrade_recipe>& upgrade = game.get_smithy().upgrade_to(gear.get_id())) {
        add(step_kind::upgrade, upgrade->get_materials());
    }
}

const std::vector<user_data::reference_entry>& user_data::reference_catalog::entries(const reference_kind kind) const {
    return lists.at(static_cast<std::size_t>(kind));
}

std::vector<const user_data::reference_entry*> user_data::reference_catalog::entries_by(const reference_kind kind, const reference_order order, const rank_filter filter) const {
    std::vector<const reference_entry*> out;
    for (const reference_entry& entry : entries(kind)) {
        if (shows(filter, entry.get_rank())) {
            out.push_back(&entry);
        }
    }
    if (order == reference_order::name) {
        std::ranges::stable_sort(out, {}, &reference_entry::get_folded_name);
    }
    return out;
}

bool user_data::reference_catalog::knows(const reference_subject& subject) const {
    return known.contains(subject);
}

std::optional<user_data::reference_subject> user_data::reference_catalog::of_item(const int item_id) const {
    const auto decoration = decorations_by_item.find(item_id);
    const reference_subject subject = decoration != decorations_by_item.end() ? reference_subject(reference_kind::decoration, decoration->second)
                                                                              : reference_subject(reference_kind::material, item_id);
    return knows(subject) ? std::optional(subject) : std::nullopt;
}

std::optional<int> user_data::reference_catalog::item_of(const reference_subject& subject) const {
    if (subject.get_kind() == reference_kind::material) {
        return subject.get_id();
    }
    const auto item = std::ranges::find(decorations_by_item, subject.get_id(), &std::pair<const int, int>::second);
    return subject.get_kind() == reference_kind::decoration && item != decorations_by_item.end() ? std::optional(item->first) : std::nullopt;
}

std::optional<user_data::reference_subject> user_data::reference_catalog::of_gear(const gear_ref& gear) const {
    const auto kind = [&gear] {
        switch (gear.get_kind()) {
            case gear_kind::piece: return reference_kind::armor;
            case gear_kind::weapon: return reference_kind::weapon;
            case gear_kind::decoration: break;
        }
        return reference_kind::decoration;
    }();
    const reference_subject subject(kind, gear.get_id());
    return knows(subject) ? std::optional(subject) : std::nullopt;
}

std::vector<user_data::reference_hits> user_data::reference_catalog::find(const std::string_view text, const rank_filter filter) const {
    const std::string wanted = util::string_tools::fold_case(util::string_tools::trim(std::string(text)));
    std::vector<reference_hits> out;
    for (const reference_kind kind : REFERENCE_KINDS) {
        std::vector<const reference_entry*> found;
        for (const reference_entry& entry : entries(kind)) {
            if (shows(filter, entry.get_rank()) && entry.get_folded_name().contains(wanted)) {
                found.push_back(&entry);
            }
        }
        if (!found.empty()) {
            out.emplace_back(kind, std::move(found));
        }
    }
    return out;
}

const std::vector<user_data::material_use>& user_data::reference_catalog::uses_of(const int item_id) const {
    static const std::vector<material_use> none;
    const auto found = uses.find(item_id);
    return found != uses.end() ? found->second : none;
}

const std::vector<int>& user_data::reference_catalog::upgrades_of(const int weapon_id) const {
    static const std::vector<int> none;
    const auto found = upgrades.find(weapon_id);
    return found != upgrades.end() ? found->second : none;
}
