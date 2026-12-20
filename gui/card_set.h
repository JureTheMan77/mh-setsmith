//
// A set as a card shows it: the set, what the search wanted and the weapon and ways its cost starts with
//

#ifndef SETSMITH_CARD_SET_H
#define SETSMITH_CARD_SET_H

#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "data_structures/armor_set.h"
#include "user_data/cost_choices.h"

class card_set {
private:
    data_structures::armor_set set;
    std::vector<std::string> desired_thresholds;
    // empty when the search named no weapon
    std::string weapon_name;
    bool blademaster;
    bool male;
    std::optional<int> start_weapon;
    user_data::cost_choices start_choices;

public:
    card_set(data_structures::armor_set set, std::vector<std::string> desired_thresholds, std::string weapon_name, const bool blademaster, const bool male,
             const std::optional<int> start_weapon, user_data::cost_choices start_choices)
        : set(std::move(set)), desired_thresholds(std::move(desired_thresholds)), weapon_name(std::move(weapon_name)), blademaster(blademaster), male(male),
          start_weapon(start_weapon), start_choices(std::move(start_choices)) {
    }

    [[nodiscard]] const data_structures::armor_set& get_set() const {
        return set;
    }

    [[nodiscard]] const std::vector<std::string>& get_desired_thresholds() const {
        return desired_thresholds;
    }

    [[nodiscard]] const std::string& get_weapon_name() const {
        return weapon_name;
    }

    [[nodiscard]] bool is_blademaster() const {
        return blademaster;
    }

    [[nodiscard]] bool is_male() const {
        return male;
    }

    [[nodiscard]] std::optional<int> get_start_weapon() const {
        return start_weapon;
    }

    [[nodiscard]] const user_data::cost_choices& get_start_choices() const {
        return start_choices;
    }
};

#endif //SETSMITH_CARD_SET_H
