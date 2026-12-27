#include "blade_minutes.h"

#include <algorithm>
#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

#include "blade_search.h"

namespace user_data {
    namespace {
        // one part of the monster with the most it could take
        struct open_part {
            std::unique_ptr<blade_search> search;
            double most;
        };
    }

    damage_result blade_minutes(const attacker& weapon, const target& monster, const move_book& book) {
        std::vector<open_part> parts;
        for (std::size_t place = 0; place < monster.get_parts().size(); place++) {
            auto search = std::make_unique<blade_search>(weapon, monster, place, book);
            const double most = search->most();
            parts.emplace_back(std::move(search), most);
        }
        // the most promising first, most of the others need no fight then
        std::vector<open_part*> order;
        for (open_part& one : parts) {
            order.push_back(&one);
        }
        std::ranges::stable_sort(order, std::greater(), &open_part::most);
        open_part* best = nullptr;
        double done = 0;
        for (open_part* one : order) {
            if (best != nullptr && one->most <= done) {
                break;
            }
            if (const double found = one->search->found().get_damage().get_total(); best == nullptr || found > done) {
                best = one;
                done = found;
            }
        }
        if (best == nullptr) {
            throw std::invalid_argument("a monster without parts");
        }
        return best->search->found_exactly();
    }
} // user_data
