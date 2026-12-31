#include "chance_list.h"

#include <format>
#include <stdexcept>

void game::check_chances(const chance_list& list, const int item_count, const std::string& what) {
    int sum = 0;
    for (const chance_item& one : list) {
        if (one.item_index < 1 || one.item_index >= item_count) {
            throw std::runtime_error(std::format("{} has the item {}, which the game does not have", what, one.item_index));
        }
        sum += one.chance;
    }
    if (sum != 100) {
        throw std::runtime_error(std::format("The chances of {} add up to {} and not to 100", what, sum));
    }
}
