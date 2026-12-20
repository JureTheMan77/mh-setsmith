#include "goal_conversion.h"

#include <array>
#include <format>
#include <map>
#include <memory>
#include <optional>
#include <stdexcept>

#include "common/string_tools.h"
#include "conversion.h"
#include "user_data/weapon_paths.h"

namespace {
    using util::string_tools;

    bool same_name(const std::string& left, const std::string& right) {
        return string_tools::fold_case(left) == string_tools::fold_case(right);
    }

    std::array<std::shared_ptr<const data_structures::armor_piece>, 5> pieces_of(const data_structures::armor_set& set) {
        return {set.get_helmet(), set.get_plate(), set.get_gauntlets(), set.get_waist(), set.get_leggings()};
    }

    // the decorations of the set, on the plate or elsewhere
    std::vector<int> decoration_ids_of(const data_structures::armor_set& set) {
        std::vector<int> ids;
        for (const auto& decorations : {set.get_equipped_decorations(), set.get_plate_decorations()}) {
            for (const auto& [id, count] : decorations) {
                ids.push_back(id);
            }
        }
        return ids;
    }

    std::optional<user_data::weapon_path> path_of(const std::string& weapon_name, const user_data::named_weapon_path& named, const data_structures::weapon_tree& weapons) {
        const std::optional<data_structures::weapon> target = weapons.find(weapon_name);
        if (!target || named.get_chain().empty() || named.get_start_index() >= named.get_chain().size()) {
            return std::nullopt;
        }
        std::vector<int> chain;
        for (const std::string& name : named.get_chain()) {
            const std::optional<data_structures::weapon> link = weapons.find(name);
            if (!link) {
                return std::nullopt;
            }
            chain.push_back(link->get_id());
        }
        if (chain.back() != target->get_id()) {
            return std::nullopt;
        }
        return user_data::weapon_path(std::move(chain), named.get_start_index(), named.get_start());
    }
}

namespace user_data {
    named_row_way name_way(const cost_row_kind kind, const int id, const cost_way& way, const data_structures::armor_set& set,
                           const data_structures::decoration_costs& decorations, const data_structures::weapon_tree& weapons) {
        switch (kind) {
        case cost_row_kind::piece: {
            for (const auto& piece : pieces_of(set)) {
                if (piece->get_id() == id) {
                    const auto& choice = std::get<data_structures::piece_choice>(way);
                    return {kind, piece->get_name(), named_piece_way(choice.get_kind(), choice.get_variant())};
                }
            }
            throw std::invalid_argument(std::format("The set has no piece {}", id));
        }
        case cost_row_kind::decoration:
            return {kind, decorations.name_of(id), std::get<int>(way)};
        case cost_row_kind::weapon: {
            const auto& path = std::get<weapon_path>(way);
            std::vector<std::string> chain;
            for (const int link : path.get_chain()) {
                chain.push_back(weapon_by_id(weapons, link).get_name());
            }
            return {kind, weapon_by_id(weapons, id).get_name(), named_weapon_path(std::move(chain), path.get_start_index(), path.get_start())};
        }
        }
        throw std::invalid_argument("Unknown row kind");
    }

    named_choices named_choices_of(const cost_choices& choices, const data_structures::armor_set& set, const data_structures::decoration_costs& decorations,
                                   const data_structures::weapon_tree& weapons) {
        named_choices named;
        for (const auto& [row, way] : choices.get_ways()) {
            named = named.with_way(name_way(row.first, row.second, way, set, decorations, weapons));
        }
        for (const auto& [weapon_id, target] : choices.get_bowgun_targets()) {
            named = named.with_bowgun_target(weapon_by_id(weapons, weapon_id).get_name(), target);
        }
        return named;
    }

    cost_choices choices_of(const named_choices& named, const data_structures::armor_set& set, const data_structures::decoration_costs& decorations,
                            const data_structures::weapon_tree& weapons) {
        cost_choices choices;
        for (const named_row_way& row : named.get_ways()) {
            if (row.get_kind() == cost_row_kind::piece) {
                const auto& way = std::get<named_piece_way>(row.get_way());
                for (const auto& piece : pieces_of(set)) {
                    if (same_name(piece->get_name(), row.get_row_name())) {
                        choices = choices.with_way(row.get_kind(), piece->get_id(), data_structures::piece_choice(piece->get_id(), way.get_kind(), way.get_variant()));
                        break;
                    }
                }
            }
            else if (row.get_kind() == cost_row_kind::decoration) {
                for (const int id : decoration_ids_of(set)) {
                    if (same_name(decorations.name_of(id), row.get_row_name())) {
                        choices = choices.with_way(row.get_kind(), id, std::get<int>(row.get_way()));
                        break;
                    }
                }
            }
            else if (const std::optional<weapon_path> path = path_of(row.get_row_name(), std::get<named_weapon_path>(row.get_way()), weapons)) {
                choices = choices.with_way(row.get_kind(), path->get_chain().back(), *path);
            }
        }
        for (const auto& [name, target] : named.get_bowgun_targets()) {
            if (const std::optional<data_structures::weapon> weapon = weapons.find(name)) {
                choices = choices.with_bowgun_target(weapon->get_id(), target);
            }
        }
        return choices;
    }

    std::string goal_name(const std::vector<std::string>& desired, const std::vector<data_structures::skill_threshold>& reached) {
        std::vector<std::string> names = desired;
        if (names.empty()) {
            for (const data_structures::skill_threshold& threshold : reached) {
                if (threshold.get_value() > 0) {
                    names.push_back(threshold.get_name());
                }
            }
        }
        if (names.empty()) {
            return "Set";
        }
        std::string text;
        for (const std::string& name : names) {
            text += (text.empty() ? "" : ", ") + name;
        }
        return text;
    }

    goal_content goal_content_of(const data_structures::armor_set& set, const bool blademaster, const bool male, const std::string& weapon_name,
                                 const std::vector<std::string>& desired, const cost_choices& choices, const data_structures::game_data& data,
                                 const data_structures::decoration_costs& decorations, const data_structures::weapon_tree& weapons) {
        return {blademaster, male, saved_set_of(set, data), weapon_name, desired, named_choices_of(choices, set, decorations, weapons)};
    }

    resolved_goal resolve_goal(const goal_set& goal, const data_structures::game_data& data, const data_structures::weapon_tree& weapons,
                               const data_structures::decoration_costs& decorations) {
        const goal_content& content = goal.get_content();
        std::vector<missing_name> missing = missing_of(content.get_set(), data);
        std::optional<int> weapon_id;
        bool weapon_found = true;
        if (!content.get_weapon_name().empty()) {
            const std::optional<data_structures::weapon> weapon = weapons.find(content.get_weapon_name());
            weapon_found = weapon.has_value();
            if (weapon) {
                weapon_id = weapon->get_id();
            }
            else {
                missing.emplace_back("weapon", content.get_weapon_name());
            }
        }
        std::map<int, data_structures::decoration> lookup;
        for (const data_structures::decoration& one : data.get_decorations()) {
            lookup.emplace(one.get_id(), one);
        }
        std::optional<data_structures::armor_set> set = set_of(content.get_set(), data, lookup, torso_inc_of(data));
        if (!weapon_found) {
            set.reset();
        }
        cost_choices choices = set ? choices_of(content.get_choices(), *set, decorations, weapons) : cost_choices();
        return {goal, std::move(set), weapon_id, std::move(choices), std::move(missing)};
    }
} // user_data
