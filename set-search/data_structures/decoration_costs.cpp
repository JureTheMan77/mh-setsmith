#include "decoration_costs.h"

#include <algorithm>
#include <format>
#include <stdexcept>

data_structures::decoration_costs::decoration_costs(std::map<int, std::string> names, std::map<int, std::uint32_t> prices,
                                                    std::map<std::pair<int, int>, std::vector<material_amount>> recipes)
    : names(std::move(names)), prices(std::move(prices)), recipes(std::move(recipes)) {
}

const std::string& data_structures::decoration_costs::checked_name(const int decoration_id) const {
    const auto found = names.find(decoration_id);
    if (found == names.end()) {
        throw std::invalid_argument(std::format("No decoration has id {}", decoration_id));
    }
    return found->second;
}

bool data_structures::decoration_costs::knows(const int decoration_id) const {
    return names.contains(decoration_id);
}

const std::string& data_structures::decoration_costs::name_of(const int decoration_id) const {
    return checked_name(decoration_id);
}

std::vector<int> data_structures::decoration_costs::variants_of(const int decoration_id) const {
    (void) checked_name(decoration_id);
    std::vector<int> out;
    for (auto at = recipes.lower_bound({decoration_id, 0}); at != recipes.end() && at->first.first == decoration_id; ++at) {
        out.push_back(at->first.second);
    }
    return out;
}

const std::vector<data_structures::material_amount>& data_structures::decoration_costs::recipe(const int decoration_id, const int variant) const {
    const auto found = recipes.find({decoration_id, variant});
    if (found == recipes.end()) {
        throw std::invalid_argument(std::format("{} has no recipe {}", checked_name(decoration_id), variant));
    }
    return found->second;
}

std::optional<std::uint32_t> data_structures::decoration_costs::price_of(const int decoration_id, const int variant) const {
    (void) recipe(decoration_id, variant);
    const auto found = prices.find(decoration_id);
    if (found == prices.end()) {
        return std::nullopt;
    }
    return std::max<std::uint32_t>(found->second >> 1, 1);
}
