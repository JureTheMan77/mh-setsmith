#include "mixed_fight.h"

#include <algorithm>
#include <cstddef>
#include <functional>
#include <map>

namespace user_data {
    namespace {
        damage_split scaled(const damage_split& whole, const double times) {
            damage_split out;
            out.add(whole, times);
            return out;
        }
    }

    damage_result mixed_fight(const std::vector<std::pair<double, damage_result>>& fights, const double rank_damage) {
        std::vector<std::pair<double, const damage_result*>> order;
        for (const auto& [share, fight] : fights) {
            if (share > 0) {
                order.emplace_back(share, &fight);
            }
        }
        if (order.empty()) {
            return {{}, {}, 0, 0, false};
        }
        const auto done = [](const auto& one) { return one.first * one.second->get_damage().get_total(); };
        std::map<std::size_t, double> by_part;
        for (const auto& one : order) {
            by_part[one.second->get_part()] += done(one);
        }
        std::ranges::stable_sort(order, std::greater{}, [&](const auto& one) { return std::pair(by_part.at(one.second->get_part()), done(one)); });
        damage_split damage;
        std::vector<fired_shots> shots;
        for (const auto& [share, fight] : order) {
            damage.add(fight->get_damage(), share * rank_damage);
            for (const fired_shots& one : fight->get_shots()) {
                damage_split sum = scaled(one.get_damage(), share * rank_damage);
                double count = one.get_count() * share;
                const auto same = std::ranges::find_if(shots, [&](const fired_shots& other) { return other.get_name() == one.get_name() && other.get_charge() == one.get_charge(); });
                if (same == shots.end()) {
                    shots.emplace_back(one.get_name(), one.get_charge(), count, sum);
                    continue;
                }
                sum.add(same->get_damage());
                count += same->get_count();
                *same = fired_shots(one.get_name(), one.get_charge(), count, sum);
            }
        }
        const damage_result& main = *order.front().second;
        return {damage, main.get_moves(), main.get_part(), main.get_sharpenings(), main.is_bouncing(), main.get_recitals(), std::move(shots), main.get_reloads()};
    }
} // user_data
