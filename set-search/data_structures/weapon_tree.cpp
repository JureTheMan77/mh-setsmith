//
// every weapon with its upgrades and materials, and the cost of a path to one of them
//

#include "weapon_tree.h"

#include <algorithm>
#include <format>
#include <iterator>
#include <ranges>
#include <stdexcept>

#include "common/string_tools.h"

namespace {
    // the smithy asks for half the stored price, FUN_09aa1540 and FUN_09aa1568 in the game
    std::uint32_t smithy_price(const data_structures::weapon& reached) {
        return reached.get_price() >> 1;
    }

    // a draw costs the same for every stone, FUN_09a9d4f0 in lobby_task
    constexpr std::uint32_t draw_price = 1000;
}

data_structures::weapon_tree::weapon_tree(std::vector<weapon> weapons, const std::vector<std::pair<int, int>>& upgrades,
                                          std::map<std::pair<int, step_kind>, std::vector<material_amount>> materials, std::set<int> felyne_weapons,
                                          const std::vector<weapon_draw>& draws)
    : weapons(std::move(weapons)), materials(std::move(materials)), felyne_weapons(std::move(felyne_weapons)) {
    std::ranges::sort(this->weapons, {}, &weapon::get_id);
    for (const auto& [index, weapon] : std::views::enumerate(this->weapons)) {
        index_by_id.emplace(weapon.get_id(), index);
    }
    for (const weapon_draw& draw : draws) {
        this->draws.emplace(draw.get_weapon_id(), draw);
    }
    for (const auto& [from_id, to_id] : upgrades) {
        parents[to_id].push_back(from_id);
    }
    for (auto& [_, from_ids] : parents) {
        std::ranges::sort(from_ids);
    }
}

bool data_structures::weapon_tree::has_weapon(const int weapon_id) const {
    return index_by_id.contains(weapon_id);
}

const data_structures::weapon& data_structures::weapon_tree::weapon_of(const int weapon_id) const {
    const auto found = index_by_id.find(weapon_id);
    if (found == index_by_id.end()) {
        throw std::out_of_range(std::format("No weapon with id {}", weapon_id));
    }
    return weapons.at(found->second);
}

bool data_structures::weapon_tree::upgrades_into(const int from_id, const int to_id) const {
    const auto found = parents.find(to_id);
    return found != parents.end() && std::ranges::find(found->second, from_id) != found->second.end();
}

std::optional<const std::vector<data_structures::material_amount>&> data_structures::weapon_tree::materials_of(const int weapon_id, const step_kind kind) const {
    const auto found = materials.find({weapon_id, kind});
    if (found == materials.end()) {
        return std::nullopt;
    }
    return found->second;
}

std::vector<data_structures::step_kind> data_structures::weapon_tree::starts_of(const int weapon_id) const {
    (void) weapon_of(weapon_id);
    std::vector<step_kind> out;
    for (const step_kind kind : {step_kind::forge, step_kind::ticket}) {
        if (materials_of(weapon_id, kind).has_value()) {
            out.push_back(kind);
        }
    }
    if (felyne_weapons.contains(weapon_id)) {
        out.push_back(step_kind::felyne);
    }
    if (draws.contains(weapon_id)) {
        out.push_back(step_kind::draw);
    }
    return out;
}

std::optional<data_structures::weapon_draw> data_structures::weapon_tree::draw_of(const int weapon_id) const {
    const auto found = draws.find(weapon_id);
    return found != draws.end() ? std::optional(found->second) : std::nullopt;
}

std::vector<data_structures::weapon_draw> data_structures::weapon_tree::draws_from(const int item_id) const {
    std::vector<weapon_draw> out;
    for (const weapon_draw& draw : draws | std::views::values) {
        if (draw.get_stone().get_item_id() == item_id) {
            out.push_back(draw);
        }
    }
    std::ranges::sort(out, {}, &weapon_draw::get_chance);
    return out;
}

std::optional<data_structures::weapon> data_structures::weapon_tree::find(const std::string& name) const {
    const std::string folded = util::string_tools::fold_case(name);
    for (const weapon& candidate : weapons) {
        if (util::string_tools::fold_case(candidate.get_name()) == folded) {
            return candidate;
        }
    }
    return std::nullopt;
}

std::vector<std::vector<int>> data_structures::weapon_tree::chains_avoiding(const int weapon_id, std::vector<int>& on_path) const {
    const auto found = parents.find(weapon_id);
    std::vector<int> open_parents;
    if (found != parents.end()) {
        std::ranges::copy_if(found->second, std::back_inserter(open_parents), [&on_path](const int parent_id) {
            return std::ranges::find(on_path, parent_id) == on_path.end();
        });
    }
    if (open_parents.empty()) {
        return {{weapon_id}};
    }
    on_path.push_back(weapon_id);
    std::vector<std::vector<int>> chains;
    for (const int parent_id : open_parents) {
        for (std::vector<int> chain : chains_avoiding(parent_id, on_path)) {
            chain.push_back(weapon_id);
            chains.push_back(std::move(chain));
        }
    }
    on_path.pop_back();
    return chains;
}

std::vector<std::vector<int>> data_structures::weapon_tree::chains_to(const int weapon_id) const {
    (void) weapon_of(weapon_id);
    std::vector<int> on_path;
    return chains_avoiding(weapon_id, on_path);
}

data_structures::weapon_cost data_structures::weapon_tree::cost(const std::vector<int>& chain, const std::size_t start_index, const step_kind start) const {
    if (start == step_kind::upgrade) {
        throw std::invalid_argument("A path cannot start with an upgrade");
    }
    if (start_index >= chain.size()) {
        throw std::invalid_argument("The start lies outside the chain");
    }
    for (std::size_t index = 1; index < chain.size(); index++) {
        if (!upgrades_into(chain.at(index - 1), chain.at(index))) {
            throw std::invalid_argument(weapon_of(chain.at(index - 1)).get_name() + " does not upgrade into " + weapon_of(chain.at(index)).get_name());
        }
    }

    std::vector<weapon_step> steps;
    const weapon& first = weapon_of(chain.at(start_index));
    if (start == step_kind::owned) {
        steps.emplace_back(first, start, 0, std::vector<material_amount>());
    }
    else if (start == step_kind::felyne) {
        if (!felyne_weapons.contains(first.get_id())) {
            throw std::invalid_argument(first.get_name() + " is not sold by the Felyne");
        }
        steps.emplace_back(first, start, first.get_price(), std::vector<material_amount>());
    }
    else if (start == step_kind::draw) {
        const std::optional<weapon_draw> draw = draw_of(first.get_id());
        if (!draw) {
            throw std::invalid_argument(first.get_name() + " is not drawn");
        }
        steps.emplace_back(first, start, draw_price, std::vector{draw->get_stone()});
    }
    else {
        const auto needed = materials_of(first.get_id(), start);
        if (!needed.has_value()) {
            throw std::invalid_argument(first.get_name() + (start == step_kind::forge ? " cannot be forged" : " has no ticket recipe"));
        }
        steps.emplace_back(first, start, smithy_price(first), *needed);
    }
    for (std::size_t index = start_index + 1; index < chain.size(); index++) {
        const weapon& next = weapon_of(chain.at(index));
        const auto needed = materials_of(next.get_id(), step_kind::upgrade);
        steps.emplace_back(next, step_kind::upgrade, smithy_price(next), needed.value_or(std::vector<material_amount>()));
    }
    return weapon_cost(std::move(steps));
}
