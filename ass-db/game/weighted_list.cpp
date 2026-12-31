#include "weighted_list.h"

#include <cstddef>
#include <format>
#include <stdexcept>

namespace {
    constexpr std::size_t most_items = 200;
}

void game::check_sum(const int sum, const int expected, const std::string& what) {
    if (sum != expected) {
        throw std::runtime_error(std::format("{} add up to {} and not to {}", what, sum, expected));
    }
}

std::vector<game::weighted_item> game::read_weighted(const loaded_module& module, const std::uint32_t list, const weighted_layout& layout, const int item_count) {
    std::vector<weighted_item> out;
    std::vector<int> sums(layout.weights.size(), 0);
    for (std::uint32_t at = list; module.u16(at) != 0; at += layout.length) {
        const int item = module.u16(at);
        if (item >= item_count || out.size() == most_items) {
            throw std::runtime_error(std::format("The list at {:#x} has the item {} at place {}, which the game does not have", list, item, out.size()));
        }
        weighted_item one{item, module.u8(at + layout.amount), {}};
        for (std::size_t way = 0; way < sums.size(); way++) {
            one.weights.push_back(module.u8(at + layout.weights[way]));
            sums[way] += one.weights.back();
        }
        out.push_back(std::move(one));
    }
    for (const int sum : sums) {
        check_sum(sum, 100, std::format("The weights at {:#x}", list));
    }
    return out;
}
