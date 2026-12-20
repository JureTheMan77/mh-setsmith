#include "combination_book.h"

#include <algorithm>
#include <cstddef>
#include <set>
#include <tuple>
#include <utility>

#include "common/string_tools.h"
#include "loaded_game.h"
#include "user_data/condition_tree.h"
#include "user_data/search_conditions.h"

namespace user_data {
    std::vector<std::string> canonical(std::vector<std::string> combination) {
        std::ranges::sort(combination, [](const std::string& left, const std::string& right) {
            return std::forward_as_tuple(util::string_tools::fold_case(left), left) < std::forward_as_tuple(util::string_tools::fold_case(right), right);
        });
        return combination;
    }

    combination_book::combination_book(std::vector<data_structures::skill_threshold> candidates) : candidates(std::move(candidates)) {
    }

    void combination_book::record(const std::vector<std::string>& combination, const bool reachable) {
        known.insert_or_assign(canonical(combination), reachable);
    }

    void combination_book::finish_first_round() {
        first_round_done = true;
    }

    bool combination_book::can_extend() const {
        return first_round_done;
    }

    bool combination_book::reachable(const std::vector<std::string>& combination) const {
        const auto found = known.find(combination);
        return found != known.end() && found->second;
    }

    bool combination_book::unreachable(const std::vector<std::string>& combination) const {
        const auto found = known.find(combination);
        return found != known.end() && !found->second;
    }

    int combination_book::skill_of(const std::string& name) const {
        const auto found = std::ranges::find(candidates, name, &data_structures::skill_threshold::get_name);
        return found == candidates.end() ? -1 : found->get_skill_id();
    }

    std::vector<std::vector<std::string>> combination_book::next_round(const std::vector<std::string>& combination) const {
        const std::vector<std::string> key = canonical(combination);
        std::set<int> skills;
        for (const std::string& name : key) {
            skills.insert(skill_of(name));
        }
        // an unreachable part of the new combination holds the added threshold, the rest is part of the reachable combination
        const auto has_unreachable_part = [&](const std::string& added) {
            for (std::size_t mask = 0; mask < (std::size_t{1} << key.size()); mask++) {
                std::vector<std::string> part{added};
                for (std::size_t index = 0; index < key.size(); index++) {
                    if ((mask >> index) & 1U) {
                        part.push_back(key.at(index));
                    }
                }
                if (unreachable(canonical(std::move(part)))) {
                    return true;
                }
            }
            return false;
        };
        std::vector<std::vector<std::string>> out;
        for (const data_structures::skill_threshold& candidate : candidates) {
            const std::string& name = candidate.get_name();
            if (!reachable({name}) || std::ranges::contains(key, name) || skills.contains(candidate.get_skill_id())) {
                continue;
            }
            std::vector<std::string> next = key;
            next.push_back(name);
            next = canonical(std::move(next));
            if (!known.contains(next) && !has_unreachable_part(name)) {
                out.push_back(std::move(next));
            }
        }
        return out;
    }

    std::vector<std::vector<std::string>> combination_book::next_round_of_size(const std::size_t size) const {
        std::set<std::vector<std::string>> seen;
        std::vector<std::vector<std::string>> out;
        for (const auto& [combination, has_set] : known) {
            if (!has_set || combination.size() != size) {
                continue;
            }
            for (std::vector<std::string>& next : next_round(combination)) {
                if (seen.insert(next).second) {
                    out.push_back(std::move(next));
                }
            }
        }
        return out;
    }

    std::size_t combination_book::size_for_all() const {
        if (for_all_size.has_value() && !next_round_of_size(for_all_size.value()).empty()) {
            return for_all_size.value();
        }
        std::size_t largest = 0;
        for (const auto& [combination, has_set] : known) {
            if (has_set) {
                largest = std::max(largest, combination.size());
            }
        }
        return largest;
    }

    std::vector<std::vector<std::string>> combination_book::next_round_for_all() const {
        return next_round_of_size(size_for_all());
    }

    void combination_book::remember_round_for_all() {
        for_all_size = size_for_all();
    }

    combination_book book_for(const search_conditions& conditions, const loaded_game& game) {
        const data_structures::game_data& data = game.get_data();
        return combination_book(data.thresholds_of_names(data.extra_candidates(enabled_part(conditions.get_condition()).get_thresholds())));
    }
} // user_data
