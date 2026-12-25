#include "set_costing.h"

#include <algorithm>
#include <array>
#include <format>
#include <map>
#include <memory>
#include <ranges>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "common/string_tools.h"
#include "data_structures/bowgun_refit.h"
#include "data_structures/material_totals.h"
#include "user_data/weapon_paths.h"

namespace user_data {
    namespace {
        using data_structures::material_amount;
        using data_structures::step_kind;

        // materials the hunter has, by folded name
        std::map<std::string, int> material_counts(const owned_list& owned) {
            std::map<std::string, int> out;
            for (const owned_material& material : owned.get_materials()) {
                out[util::string_tools::fold_case(material.get_name())] += material.get_count();
            }
            return out;
        }

        std::vector<material_need> with_have(const std::vector<material_amount>& amounts, const std::map<std::string, int>& counts) {
            std::vector<material_need> out;
            for (const material_amount& amount : amounts) {
                const auto found = counts.find(util::string_tools::fold_case(amount.get_item_name()));
                out.emplace_back(amount.get_item_id(), amount.get_item_name(), found == counts.end() ? 0 : found->second, amount.get_amount());
            }
            return out;
        }

        std::vector<material_amount> times(const std::vector<material_amount>& amounts, const int count) {
            std::vector<material_amount> out;
            for (const material_amount& amount : amounts) {
                out.emplace_back(amount.get_item_id(), amount.get_item_name(), amount.get_amount() * count);
            }
            return out;
        }

        bool starts_owned(const cost_option& option) {
            const weapon_path* path = std::get_if<weapon_path>(&option.get_way());
            return path != nullptr && path->get_start() == step_kind::owned;
        }

        bool starts_drawn(const cost_option& option) {
            const weapon_path* path = std::get_if<weapon_path>(&option.get_way());
            return path != nullptr && path->get_start() == step_kind::draw;
        }

        // The player's way when it is still offered, otherwise the first cheapest, at the same price one from the hunter's own weapon, unknown prices last.
        // Chance decides over a draw, so it comes after every other way.
        std::optional<std::size_t> chosen_of(const std::vector<cost_option>& options, const std::optional<cost_way>& picked) {
            if (picked) {
                for (std::size_t index = 0; index < options.size(); index++) {
                    if (options.at(index).get_way() == *picked) {
                        return index;
                    }
                }
            }
            std::optional<std::size_t> best;
            for (std::size_t index = 0; index < options.size(); index++) {
                if (!best || (starts_drawn(options.at(*best)) && !starts_drawn(options.at(index)))) {
                    best = index;
                    continue;
                }
                if (starts_drawn(options.at(index)) && !starts_drawn(options.at(*best))) {
                    continue;
                }
                const std::optional<std::uint64_t> price = options.at(index).get_price();
                const std::optional<std::uint64_t> best_price = options.at(*best).get_price();
                if (price && (!best_price || *price < *best_price || (*price == *best_price && starts_owned(options.at(index)) && !starts_owned(options.at(*best))))) {
                    best = index;
                }
            }
            return best;
        }

        // Forge, Forge 2, Ticket, Felyne: the number only when the kind has several recipes
        std::string piece_label(const data_structures::piece_choice& choice, const std::vector<data_structures::piece_choice>& ways) {
            if (choice.get_kind() == step_kind::felyne) {
                return "Felyne";
            }
            const std::string kind = choice.get_kind() == step_kind::forge ? "Forge" : "Ticket";
            std::size_t same = 0;
            std::size_t position = 0;
            for (const data_structures::piece_choice& way : ways) {
                if (way.get_kind() == choice.get_kind()) {
                    same++;
                    position = way == choice ? same : position;
                }
            }
            return same > 1 && position > 1 ? std::format("{} {}", kind, position) : kind;
        }

        const owned_armor* owned_piece(const data_structures::armor_piece& piece, const owned_list& owned) {
            const std::string name = util::string_tools::fold_case(piece.get_name());
            for (const owned_armor& have : owned.get_armor()) {
                if (have.get_type() >= 1 && have.get_type() <= 5 && data_structures::get_armor_piece_type(have.get_type()) == piece.get_type() &&
                    util::string_tools::fold_case(have.get_name()) == name) {
                    return &have;
                }
            }
            return nullptr;
        }

        // the hunter's copy, or as the game hands it out
        data_structures::bowgun_state bowgun_start(const data_structures::weapon& weapon, const owned_list& owned) {
            const std::optional<owned_weapon> copy = owned_copy(owned, weapon);
            return copy ? copy->get_bowgun().value_or(data_structures::bowgun_state()) : data_structures::bowgun_state();
        }

        class costing {
        private:
            const owned_list& owned;
            const cost_choices& choices;
            const data_structures::armor_costs& armor;
            const data_structures::weapon_tree& weapons;
            const data_structures::decoration_costs& decorations;
            std::map<std::string, int> counts;

        public:
            std::vector<cost_row> rows;
            int defence_before = 0;
            int defence_after = 0;

            costing(const owned_list& owned, const cost_choices& choices, const data_structures::armor_costs& armor, const data_structures::weapon_tree& weapons,
                    const data_structures::decoration_costs& decorations)
                : owned(owned), choices(choices), armor(armor), weapons(weapons), decorations(decorations), counts(material_counts(owned)) {
            }

            void add_piece(const data_structures::armor_piece& piece) {
                const int id = piece.get_id();
                const owned_armor* have = owned_piece(piece, owned);
                const int level = have ? have->get_level() : 0;
                const data_structures::armor_upgrade full = armor.upgrade_of(id, 0, false);
                const int highest = full.get_steps().empty() ? 0 : full.get_steps().back().get_level();
                std::optional<data_structures::armor_upgrade> upgrade;
                if (level < highest) {
                    upgrade = armor.upgrade_of(id, level, false);
                }
                defence_before += full.get_defence() + 2 * level;
                defence_after += full.get_defence() + 2 * std::max(level, highest);
                std::vector<cost_option> options;
                std::optional<std::size_t> chosen;
                std::optional<std::uint64_t> price = 0;
                std::vector<material_need> materials;
                if (!have) {
                    const std::vector<data_structures::piece_choice> ways = armor.ways_to_get(id);
                    for (const data_structures::piece_choice& way : ways) {
                        options.emplace_back(way, piece_label(way, ways), armor.cost_of(way).get_price());
                    }
                    chosen = chosen_of(options, choices.find(cost_row_kind::piece, id));
                    price = chosen ? options.at(*chosen).get_price() : std::nullopt;
                    if (chosen) {
                        materials = with_have(armor.cost_of(std::get<data_structures::piece_choice>(options.at(*chosen).get_way())).get_materials(), counts);
                    }
                }
                rows.emplace_back(cost_row_kind::piece, id, piece.get_name(), have != nullptr, have ? 1 : 0, 1, 0, std::move(options), chosen, price, std::move(materials), level,
                                  std::move(upgrade), std::nullopt);
            }

            void add_decoration(const int id, const int need) {
                const std::string& name = decorations.name_of(id);
                int have = 0;
                int attached = 0;
                for (const owned_decoration& jewel : owned.get_decorations()) {
                    if (util::string_tools::fold_case(jewel.get_name()) == util::string_tools::fold_case(name)) {
                        have += jewel.get_in_box() + jewel.get_attached();
                        attached += jewel.get_attached();
                    }
                }
                const int missing = std::max(need - have, 0);
                std::vector<cost_option> options;
                std::optional<std::size_t> chosen;
                std::optional<std::uint64_t> price = 0;
                std::vector<material_need> materials;
                if (missing > 0) {
                    const std::vector<int> variants = decorations.variants_of(id);
                    for (const auto& [index, variant] : std::views::enumerate(variants)) {
                        const std::optional<std::uint32_t> each = decorations.price_of(id, variant);
                        options.emplace_back(variant, variants.size() > 1 ? std::format("Recipe {}", index + 1) : "Recipe",
                                             each ? std::optional<std::uint64_t>(std::uint64_t{*each} * static_cast<std::uint64_t>(missing)) : std::nullopt);
                    }
                    chosen = chosen_of(options, choices.find(cost_row_kind::decoration, id));
                    price = chosen ? options.at(*chosen).get_price() : std::nullopt;
                    if (chosen) {
                        materials = with_have(times(decorations.recipe(id, std::get<int>(options.at(*chosen).get_way())), missing), counts);
                    }
                }
                rows.emplace_back(cost_row_kind::decoration, id, name, false, have, need, attached, std::move(options), chosen, price, std::move(materials), 0, std::nullopt,
                                  std::nullopt);
            }

            void add_weapon(const int id) {
                const std::vector<weapon_path> paths = weapon_paths(weapons, id, owned);
                const bool have = std::ranges::any_of(paths, [](const weapon_path& path) {
                    return path.get_start() == step_kind::owned && path.get_start_index() + 1 == path.get_chain().size();
                });
                std::vector<cost_option> options;
                std::optional<std::size_t> chosen;
                std::optional<std::uint64_t> price = 0;
                std::vector<material_need> materials;
                if (!have) {
                    for (const weapon_path& path : paths) {
                        options.emplace_back(path, weapon_path_label(weapons, path),
                                             weapons.cost(path.get_chain(), path.get_start_index(), path.get_start()).get_total_price());
                    }
                    chosen = chosen_of(options, choices.find(cost_row_kind::weapon, id));
                    price = chosen ? options.at(*chosen).get_price() : std::nullopt;
                    if (chosen) {
                        const weapon_path& path = std::get<weapon_path>(options.at(*chosen).get_way());
                        materials = with_have(weapons.cost(path.get_chain(), path.get_start_index(), path.get_start()).get_total_materials(), counts);
                    }
                }
                const data_structures::weapon& weapon = weapon_by_id(weapons, id);
                rows.emplace_back(cost_row_kind::weapon, id, weapon.get_name(), have, have ? 1 : 0, 1, 0, std::move(options), chosen, price, std::move(materials), 0,
                                  std::nullopt, refit_of(weapon));
            }

            // from the hunter's copy or as the game hands it out
            [[nodiscard]] std::optional<bowgun_upgrade> refit_of(const data_structures::weapon& weapon) const {
                if (!data_structures::is_bowgun(weapon.get_class())) {
                    return std::nullopt;
                }
                const data_structures::bowgun_state from = bowgun_start(weapon, owned);
                const data_structures::bowgun_state to = bowgun_goal(weapon, owned, choices);
                return bowgun_upgrade(from, to, data_structures::bowgun_refit::cost(weapon, from, to).get_price());
            }

            [[nodiscard]] std::vector<material_need> totals(const bool upgrade) const {
                std::vector<std::vector<material_amount>> lists;
                for (const cost_row& row : rows) {
                    if (upgrade) {
                        if (row.get_upgrade()) {
                            lists.push_back(row.get_upgrade()->get_total_materials());
                        }
                        continue;
                    }
                    std::vector<material_amount> list;
                    for (const material_need& material : row.get_materials()) {
                        list.emplace_back(material.get_item_id(), material.get_name(), material.get_need());
                    }
                    lists.push_back(std::move(list));
                }
                return with_have(data_structures::material_totals(lists), counts);
            }
        };
    }

    std::vector<material_need> needs_of(const std::vector<data_structures::material_amount>& materials, const owned_list& owned) {
        return with_have(materials, material_counts(owned));
    }

    std::expected<set_cost, cost_gap> cost_of_set(const data_structures::armor_set& set, const std::optional<int> weapon_id, const owned_list& owned,
                                                  const cost_choices& choices, const data_structures::armor_costs& armor, const data_structures::weapon_tree& weapons,
                                                  const data_structures::decoration_costs& decorations) {
        const std::array<std::shared_ptr<const data_structures::armor_piece>, 5> pieces = {set.get_helmet(), set.get_plate(), set.get_gauntlets(), set.get_waist(),
                                                                                     set.get_leggings()};
        for (const std::shared_ptr<const data_structures::armor_piece>& piece : pieces) {
            if (!armor.knows(piece->get_id())) {
                return std::unexpected(cost_gap(cost_row_kind::piece, piece->get_id()));
            }
        }
        std::map<int, int> jewels = set.get_equipped_decorations();
        for (const auto& [id, count] : set.get_plate_decorations()) {
            jewels[id] += count;
        }
        std::vector<std::pair<std::string, int>> by_name;
        for (const auto& [id, count] : jewels) {
            if (!decorations.knows(id)) {
                return std::unexpected(cost_gap(cost_row_kind::decoration, id));
            }
            by_name.emplace_back(decorations.name_of(id), id);
        }
        if (weapon_id && !weapons.has_weapon(*weapon_id)) {
            return std::unexpected(cost_gap(cost_row_kind::weapon, *weapon_id));
        }
        // a save editor or a hand-edited file can give the hunter a level or attachment the game never makes
        for (const std::shared_ptr<const data_structures::armor_piece>& piece : pieces) {
            const owned_armor* have = owned_piece(*piece, owned);
            if (have != nullptr && have->get_level() < 0) {
                return std::unexpected(cost_gap(cost_row_kind::piece, piece->get_id()));
            }
        }
        if (weapon_id) {
            const data_structures::weapon& weapon = weapon_by_id(weapons, *weapon_id);
            const std::optional<owned_weapon> copy = data_structures::is_bowgun(weapon.get_class()) ? owned_copy(owned, weapon) : std::nullopt;
            if (copy && copy->get_bowgun() && !data_structures::bowgun_refit::fits(weapon, *copy->get_bowgun())) {
                return std::unexpected(cost_gap(cost_row_kind::weapon, *weapon_id));
            }
        }
        costing out(owned, choices, armor, weapons, decorations);
        for (const std::shared_ptr<const data_structures::armor_piece>& piece : pieces) {
            out.add_piece(*piece);
        }
        std::ranges::sort(by_name);
        for (const auto& [_, id] : by_name) {
            out.add_decoration(id, jewels.at(id));
        }
        if (weapon_id) {
            out.add_weapon(*weapon_id);
        }
        std::vector<material_need> materials = out.totals(false);
        std::vector<material_need> upgrade_materials = out.totals(true);
        return set_cost(std::move(out.rows), std::move(materials), std::move(upgrade_materials), out.defence_before, out.defence_after);
    }

    data_structures::bowgun_state bowgun_goal(const data_structures::weapon& weapon, const owned_list& owned, const cost_choices& choices) {
        using data_structures::bowgun_state;
        if (!data_structures::is_bowgun(weapon.get_class())) {
            return {};
        }
        const bowgun_state from = bowgun_start(weapon, owned);
        if (const std::optional<bowgun_state> target = choices.find_bowgun_target(weapon.get_id())) {
            try {
                static_cast<void>(data_structures::bowgun_refit::cost(weapon, from, *target));
                return *target;
            }
            catch (const std::invalid_argument&) {
                // the target is out of reach from the state the hunter has now
            }
        }
        return {bowgun_state::highest_stage, from.get_attachments()};
    }
} // user_data
