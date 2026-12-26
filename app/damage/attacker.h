//
// A weapon with the skills of the hunter, as the damage needs it.
//

#ifndef MHFU_APP_ATTACKER_H
#define MHFU_APP_ATTACKER_H

#include <optional>
#include <set>
#include <utility>
#include <vector>

#include "data_structures/weapon_class.h"
#include "search_session/attribute_value.h"
#include "search_session/weapon_sharpness.h"
#include "search_session/weapon_shells.h"

namespace user_data {
    class attacker {
    private:
        //// these fields cannot be changed
        data_structures::weapon_class kind;
        int attack;
        int affinity;
        std::vector<attribute_value> attributes;
        std::optional<weapon_sharpness> sharpness;
        std::set<int> thresholds;
        std::optional<weapon_shells> shells;
        std::vector<int> notes;
        ////

    public:
        attacker(const data_structures::weapon_class kind, const int attack, const int affinity, std::vector<attribute_value> attributes, const std::optional<weapon_sharpness>& sharpness,
                 std::set<int> thresholds, const std::optional<weapon_shells>& shells = std::nullopt, std::vector<int> notes = {})
            : kind(kind), attack(attack), affinity(affinity), attributes(std::move(attributes)), sharpness(sharpness), thresholds(std::move(thresholds)), shells(shells), notes(std::move(notes)) {
        }

        [[nodiscard]] data_structures::weapon_class get_class() const {
            return kind;
        }

        // the raw number of the game with the skills
        [[nodiscard]] int get_attack() const {
            return attack;
        }

        // with the skills, without what the colour of the blade adds
        [[nodiscard]] int get_affinity() const {
            return affinity;
        }

        // the raw numbers of the game with the skills, two when each of two swords has its own
        [[nodiscard]] const std::vector<attribute_value>& get_attributes() const {
            return attributes;
        }

        // at the level the skills give
        [[nodiscard]] const std::optional<weapon_sharpness>& get_sharpness() const {
            return sharpness;
        }

        [[nodiscard]] const std::set<int>& get_thresholds() const {
            return thresholds;
        }

        // whether the skill is reached, by its id in threshold_ids
        [[nodiscard]] bool has(const int threshold) const {
            return thresholds.contains(threshold);
        }

        // of a Gunlance
        [[nodiscard]] const std::optional<weapon_shells>& get_shells() const {
            return shells;
        }

        // of a Hunting Horn, ids of NOTE from the left
        [[nodiscard]] const std::vector<int>& get_notes() const {
            return notes;
        }

        [[nodiscard]] attacker with_attack(const int other) const {
            return {kind, other, affinity, attributes, sharpness, thresholds, shells, notes};
        }
    };
} // user_data

#endif //MHFU_APP_ATTACKER_H
