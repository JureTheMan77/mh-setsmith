#include "weapon_tree_layout.h"

#include <algorithm>
#include <map>
#include <ranges>

namespace user_data {
    weapon_tree_layout::weapon_tree_layout(std::vector<weapon_tree_node> nodes, std::vector<std::pair<int, int>> edges, const int levels, const int widest, const int target_level)
        : nodes(std::move(nodes)), edges(std::move(edges)), levels(levels), widest(widest), target_level(target_level) {
    }

    const weapon_tree_node* weapon_tree_layout::find(const int weapon_id) const {
        const auto found = std::ranges::find(nodes, weapon_id, &weapon_tree_node::get_weapon_id);
        return found == nodes.end() ? nullptr : &*found;
    }

    weapon_tree_layout layout_chains(const std::vector<std::vector<int>>& chains) {
        std::map<int, int> distance;
        int longest = -1;
        for (const std::vector<int>& chain : chains) {
            for (std::size_t index = 0; index < chain.size(); index++) {
                const int away = static_cast<int>(chain.size() - 1 - index);
                const auto [place, fresh] = distance.try_emplace(chain.at(index), away);
                place->second = std::max(place->second, away);
                longest = std::max(longest, place->second);
            }
        }
        std::vector<std::vector<int>> rows(static_cast<std::size_t>(longest + 1));
        std::vector<std::pair<int, int>> edges;
        for (const std::vector<int>& chain : chains) {
            for (std::size_t index = 0; index < chain.size(); index++) {
                std::vector<int>& row = rows.at(static_cast<std::size_t>(longest - distance.at(chain.at(index))));
                if (!std::ranges::contains(row, chain.at(index))) {
                    row.push_back(chain.at(index));
                }
                if (index > 0 && !std::ranges::contains(edges, std::pair(chain.at(index - 1), chain.at(index)))) {
                    edges.emplace_back(chain.at(index - 1), chain.at(index));
                }
            }
        }
        std::vector<weapon_tree_node> nodes;
        int widest = 0;
        for (const auto& [level, row] : std::views::enumerate(rows)) {
            for (const auto& [column, id] : std::views::enumerate(row)) {
                nodes.emplace_back(id, static_cast<int>(level), static_cast<int>(column));
            }
            widest = std::max(widest, static_cast<int>(row.size()));
        }
        return {std::move(nodes), std::move(edges), static_cast<int>(rows.size()), widest, static_cast<int>(rows.size()) - 1};
    }

    weapon_tree_layout layout_around(const std::vector<std::vector<int>>& chains, std::function_ref<const std::vector<int>&(int)> next) {
        const weapon_tree_layout above = layout_chains(chains);
        const int target = chains.front().back();
        std::vector<std::pair<int, int>> edges = above.get_edges();
        std::vector<int> order; // as they are first met, so that the upgrades of one weapon stand together
        std::map<int, int> distance;
        std::vector<int> path = {target};
        const auto descend = [&](const auto& self, const int from, const int depth) -> void {
            for (const int to : next(from)) {
                if (!std::ranges::contains(edges, std::pair(from, to))) {
                    edges.emplace_back(from, to);
                }
                if (std::ranges::contains(path, to)) {
                    continue;
                }
                // a weapon above keeps its place
                const bool back = above.find(to) != nullptr;
                const int away = back ? depth : depth + 1;
                if (!back) {
                    const auto [place, fresh] = distance.try_emplace(to, away);
                    if (fresh) {
                        order.push_back(to);
                    }
                    else if (place->second >= away) {
                        continue;
                    }
                    place->second = away;
                }
                path.push_back(to);
                self(self, to, away);
                path.pop_back();
            }
        };
        descend(descend, target, 0);
        std::vector<weapon_tree_node> nodes = above.get_nodes();
        int widest = above.get_widest();
        int levels = above.get_levels();
        std::map<int, int> counts;
        for (const int id : order) {
            const int level = above.get_target_level() + distance.at(id);
            nodes.emplace_back(id, level, counts[level]++);
            widest = std::max(widest, counts[level]);
            levels = std::max(levels, level + 1);
        }
        std::ranges::stable_sort(nodes, {}, &weapon_tree_node::get_level);
        return {std::move(nodes), std::move(edges), levels, widest, above.get_target_level()};
    }
} // user_data
