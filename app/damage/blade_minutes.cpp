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
            double found = 0;
        };

        // the finest search adds at most so much, parts closer than this are all searched to the end
        constexpr double close = 0.06;
    }

    damage_result blade_minutes(const attacker& weapon, const target& monster, const move_book& book) {
        const int reach = book.reach_of(weapon.get_class());
        std::vector<open_part> parts;
        bool any = false;
        for (std::size_t place = 0; place < monster.get_parts().size(); place++) {
            if (!monster.get_aims().can_hit(place)) {
                continue;
            }
            any = true;
            // the shells of a gunlance go no higher than the lance
            if (!monster.get_parts().at(place).is_reached_by(reach)) {
                continue;
            }
            auto search = std::make_unique<blade_search>(weapon, monster, place, book);
            const double most = search->most();
            parts.push_back({std::move(search), most});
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
            one->found = one->search->found().get_damage().get_total();
            if (best == nullptr || one->found > done) {
                best = one;
                done = one->found;
            }
        }
        if (!any) {
            throw std::invalid_argument("a monster without parts");
        }
        if (best == nullptr) {
            return {{}, {}, 0, 0, false};
        }
        damage_result out = best->search->found_exactly();
        for (const open_part* one : order) {
            if (one != best && one->found >= done * (1 - close)) {
                if (damage_result other = one->search->found_exactly(); other.get_damage().get_total() > out.get_damage().get_total()) {
                    out = std::move(other);
                }
            }
        }
        return out;
    }
} // user_data
