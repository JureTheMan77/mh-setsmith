//
// what a saved search asked for, by name, so it stays readable after an import that numbers everything anew
//

#ifndef MHFU_APP_SEARCH_CONDITIONS_H
#define MHFU_APP_SEARCH_CONDITIONS_H
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "condition_group.h"
#include "condition_tree.h"
#include "data_structures/exclusions.h"

namespace user_data {
    // the most penalties a set may reach that stands for no limit
    constexpr int ANY_PENALTIES = 1000;

    class search_conditions {
    private:
        condition_group condition;
        bool blademaster;
        bool male;
        int weapon_decoration_slots;
        // empty when the search named no weapon
        std::string weapon_name;
        data_structures::exclusions excluded;
        int max_negative_thresholds;
        std::uint32_t max_solutions;
        // leave out what the hunter of the owned list cannot get yet
        bool only_reachable = false;

    public:
        search_conditions(condition_group condition, const bool blademaster, const bool male, const int weapon_decoration_slots, std::string weapon_name,
                          data_structures::exclusions excluded, const int max_negative_thresholds, const std::uint32_t max_solutions)
            : condition(std::move(condition)), blademaster(blademaster), male(male), weapon_decoration_slots(weapon_decoration_slots),
              weapon_name(std::move(weapon_name)), excluded(std::move(excluded)), max_negative_thresholds(max_negative_thresholds), max_solutions(max_solutions) {
        }

        // a search without groups, every threshold on the top
        search_conditions(const std::vector<std::string>& desired_thresholds, const bool blademaster, const bool male, const int weapon_decoration_slots,
                          std::string weapon_name, data_structures::exclusions excluded, const int max_negative_thresholds, const std::uint32_t max_solutions)
            : search_conditions(condition_group::all_of(desired_thresholds), blademaster, male, weapon_decoration_slots, std::move(weapon_name), std::move(excluded),
                                max_negative_thresholds, max_solutions) {
        }

        [[nodiscard]] const condition_group& get_condition() const {
            return condition;
        }

        // the enabled thresholds of the tree, the ones the search asks for
        [[nodiscard]] std::vector<std::string> wanted_thresholds() const {
            return wanted_names(condition);
        }

        [[nodiscard]] bool is_blademaster() const {
            return blademaster;
        }

        [[nodiscard]] bool is_male() const {
            return male;
        }

        [[nodiscard]] int get_weapon_decoration_slots() const {
            return weapon_decoration_slots;
        }

        [[nodiscard]] const std::string& get_weapon_name() const {
            return weapon_name;
        }

        [[nodiscard]] const data_structures::exclusions& get_excluded() const {
            return excluded;
        }

        [[nodiscard]] int get_max_negative_thresholds() const {
            return max_negative_thresholds;
        }

        [[nodiscard]] std::uint32_t get_max_solutions() const {
            return max_solutions;
        }

        [[nodiscard]] bool is_only_reachable() const {
            return only_reachable;
        }

        // the same search with one part changed
        [[nodiscard]] search_conditions with_condition(condition_group other) const;
        [[nodiscard]] search_conditions with_max_solutions(std::uint32_t count) const;
        [[nodiscard]] search_conditions with_only_reachable(bool only) const;

        // the names added to the exclusions, one already there in any case is not repeated
        [[nodiscard]] search_conditions with_left_out(const std::vector<std::string>& pieces, const std::vector<std::string>& decorations) const;

        // the thresholds, the style, the sex and the weapon in one line, for a list of saved searches
        [[nodiscard]] std::string describe() const;

        // the style, the sex and the weapon or its slots, the part of describe after the thresholds
        [[nodiscard]] std::string hunter_text() const;

        // the name a new saved search is offered, condition_text of the tree
        [[nodiscard]] std::string suggested_name() const;

        [[nodiscard]] bool operator==(const search_conditions& other) const = default;
    };
} // user_data

#endif //MHFU_APP_SEARCH_CONDITIONS_H
