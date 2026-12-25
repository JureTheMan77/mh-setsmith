#include "weapon_paths.h"

#include <algorithm>
#include <format>
#include <ranges>
#include <stdexcept>

#include "common/string_tools.h"

namespace user_data {
    std::string start_kind_text(const data_structures::step_kind kind) {
        switch (kind) {
            case data_structures::step_kind::owned:
                return "have";
            case data_structures::step_kind::forge:
                return "forge";
            case data_structures::step_kind::ticket:
                return "ticket";
            case data_structures::step_kind::felyne:
                return "Felyne";
            case data_structures::step_kind::draw:
                return "??????";
            case data_structures::step_kind::upgrade:
                break;
        }
        throw std::invalid_argument("A path cannot start with an upgrade");
    }

    std::string start_text(const data_structures::weapon_tree& weapons, const int weapon_id, const data_structures::step_kind kind) {
        const std::string text = start_kind_text(kind);
        const std::optional<data_structures::weapon_draw> draw = kind == data_structures::step_kind::draw ? weapons.draw_of(weapon_id) : std::nullopt;
        return draw ? std::format("{} {} ({}%)", draw->get_stone().get_item_name(), text, draw->get_chance()) : text;
    }

    const data_structures::weapon& weapon_by_id(const data_structures::weapon_tree& weapons, const int weapon_id) {
        const std::vector<data_structures::weapon>& all = weapons.get_weapons();
        const auto found = std::ranges::lower_bound(all, weapon_id, {}, &data_structures::weapon::get_id);
        if (found == all.end() || found->get_id() != weapon_id) {
            throw std::invalid_argument(std::format("No weapon has id {}", weapon_id));
        }
        return *found;
    }

    std::optional<owned_weapon> owned_copy(const owned_list& owned, const data_structures::weapon& weapon) {
        const std::string name = util::string_tools::fold_case(weapon.get_name());
        const auto found = std::ranges::find_if(owned.get_weapons(), [&](const owned_weapon& have) {
            return have.is_ranged() == weapon.is_ranged() && util::string_tools::fold_case(have.get_name()) == name;
        });
        if (found == owned.get_weapons().end()) {
            return std::nullopt;
        }
        return *found;
    }

    std::vector<weapon_path> weapon_paths(const data_structures::weapon_tree& weapons, const int weapon_id, const owned_list& owned) {
        std::vector<weapon_path> out;
        // where chains meet, the part from a start on is the same way, it is kept once
        const auto add = [&](const std::vector<int>& chain, const std::size_t index, const data_structures::step_kind kind) {
            const bool seen = std::ranges::any_of(out, [&](const weapon_path& path) {
                return path.get_start() == kind && std::ranges::equal(path.get_chain() | std::views::drop(path.get_start_index()), chain | std::views::drop(index));
            });
            if (!seen) {
                out.emplace_back(chain, index, kind);
            }
        };
        for (const std::vector<int>& chain : weapons.chains_to(weapon_id)) {
            for (std::size_t index = chain.size(); index-- > 0;) {
                if (owned_copy(owned, weapon_by_id(weapons, chain.at(index)))) {
                    add(chain, index, data_structures::step_kind::owned);
                }
                for (const data_structures::step_kind kind : weapons.starts_of(chain.at(index))) {
                    add(chain, index, kind);
                }
            }
        }
        return out;
    }

    std::string weapon_path_label(const data_structures::weapon_tree& weapons, const weapon_path& path) {
        const std::size_t steps = path.get_chain().size() - 1 - path.get_start_index();
        const int start_id = path.get_chain().at(path.get_start_index());
        return std::format("from {}, {}, {} step{}", weapon_by_id(weapons, start_id).get_name(), start_text(weapons, start_id, path.get_start()), steps,
                           steps == 1 ? "" : "s");
    }
} // user_data
