#include "armor_costs.h"

#include <algorithm>
#include <format>
#include <iterator>
#include <stdexcept>
#include <string>
#include <utility>

data_structures::armor_costs::armor_costs(std::vector<armor_price> prices, std::map<std::tuple<int, step_kind, int>, std::vector<material_amount>> recipes,
                                          std::map<int, std::vector<armor_upgrade_step>> upgrades, std::set<int> felyne_pieces)
    : recipes(std::move(recipes)), upgrades(std::move(upgrades)), felyne_pieces(std::move(felyne_pieces)) {
    for (armor_price& price : prices) {
        const int id = price.get_id();
        this->prices.emplace(id, std::move(price));
    }
    for (auto& [_, steps] : this->upgrades) {
        std::ranges::sort(steps, {}, &armor_upgrade_step::get_level);
    }
}

const data_structures::armor_price& data_structures::armor_costs::price_of(const int piece_id) const {
    const auto found = prices.find(piece_id);
    if (found == prices.end()) {
        throw std::invalid_argument(std::format("No armor piece has id {}", piece_id));
    }
    return found->second;
}

bool data_structures::armor_costs::knows(const int piece_id) const {
    return prices.contains(piece_id);
}

std::vector<data_structures::piece_choice> data_structures::armor_costs::ways_to_get(const int piece_id) const {
    (void) price_of(piece_id);
    std::vector<piece_choice> out;
    for (const step_kind kind : {step_kind::forge, step_kind::ticket}) {
        for (auto at = recipes.lower_bound({piece_id, kind, 0}); at != recipes.end() && std::get<0>(at->first) == piece_id && std::get<1>(at->first) == kind; ++at) {
            out.emplace_back(piece_id, kind, std::get<2>(at->first));
        }
    }
    if (felyne_pieces.contains(piece_id)) {
        out.emplace_back(piece_id, step_kind::felyne, 0);
    }
    return out;
}

data_structures::piece_cost data_structures::armor_costs::cost_of(const piece_choice& choice) const {
    const armor_price& piece = price_of(choice.get_piece_id());
    switch (choice.get_kind()) {
        case step_kind::owned:
            return {choice, 0, {}};
        case step_kind::felyne:
            if (!felyne_pieces.contains(piece.get_id())) {
                throw std::invalid_argument(piece.get_name() + " is not sold by the Felyne");
            }
            return {choice, piece.get_price(), {}};
        case step_kind::forge:
        case step_kind::ticket: {
            const auto found = recipes.find({piece.get_id(), choice.get_kind(), choice.get_variant()});
            if (found == recipes.end()) {
                throw std::invalid_argument(std::format("{} has no {} recipe {}", piece.get_name(), choice.get_kind() == step_kind::forge ? "forge" : "ticket",
                                                        choice.get_variant()));
            }
            return {choice, piece.get_price() >> 1, found->second};
        }
        case step_kind::draw:
        case step_kind::upgrade:
            break;
    }
    throw std::invalid_argument(piece.get_name() + " is obtained, not upgraded into, armor upgrades go by level");
}

data_structures::armor_upgrade data_structures::armor_costs::upgrade_of(const int piece_id, const int from_level, const bool extended) const {
    const armor_price& piece = price_of(piece_id);
    std::vector<armor_upgrade_step> allowed;
    if (const auto found = upgrades.find(piece_id); found != upgrades.end()) {
        std::ranges::copy_if(found->second, std::back_inserter(allowed), [&](const armor_upgrade_step& step) { return extended || !step.is_extended(); });
    }
    const int highest = allowed.empty() ? 0 : allowed.back().get_level();
    if (from_level < 0 || from_level > highest) {
        throw std::invalid_argument(std::format("{} cannot be at level {}, its highest is {}", piece.get_name(), from_level, highest));
    }
    std::erase_if(allowed, [&](const armor_upgrade_step& step) { return step.get_level() <= from_level; });
    return {piece.get_defence() + 2 * from_level, piece.get_defence() + 2 * highest, std::move(allowed)};
}

data_structures::armor_set_cost data_structures::armor_costs::cost(const std::vector<piece_choice>& choices) const {
    std::vector<piece_cost> pieces;
    for (const piece_choice& choice : choices) {
        pieces.push_back(cost_of(choice));
    }
    return armor_set_cost(std::move(pieces));
}
