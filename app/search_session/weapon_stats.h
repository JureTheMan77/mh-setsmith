//
// The properties of a weapon as the game stores them, before skills and attachments.
//

#ifndef MHFU_APP_WEAPON_STATS_H
#define MHFU_APP_WEAPON_STATS_H

#include <optional>
#include <utility>
#include <vector>

#include "attribute_value.h"
#include "bow_coatings.h"
#include "bow_shot.h"
#include "bowgun_stats.h"
#include "data_structures/weapon_class.h"
#include "weapon_sharpness.h"
#include "weapon_shells.h"

namespace user_data {
    class weapon_stats {
    private:
        //// these fields cannot be changed
        data_structures::weapon_class kind;
        int attack;        // raw
        int attack_factor; // the game shows attack * factor / 100
        int defence;
        int affinity;      // percent, can be negative
        std::vector<attribute_value> attributes;
        std::optional<weapon_sharpness> sharpness;
        std::optional<bowgun_stats> bowgun;
        std::vector<bow_shot> shots; // by charge level, with the one of Capacity Up
        std::optional<weapon_shells> shells;
        std::vector<int> notes;
        bow_coatings coatings;
        ////

    public:
        weapon_stats(const data_structures::weapon_class kind, const int attack, const int attack_factor, const int defence, const int affinity,
                     std::vector<attribute_value> attributes, std::optional<weapon_sharpness> sharpness, std::optional<bowgun_stats> bowgun, std::vector<bow_shot> shots,
                     const std::optional<weapon_shells>& shells = std::nullopt, std::vector<int> notes = {}, const bow_coatings& coatings = {})
            : kind(kind), attack(attack), attack_factor(attack_factor), defence(defence), affinity(affinity), attributes(std::move(attributes)),
              sharpness(std::move(sharpness)), bowgun(std::move(bowgun)), shots(std::move(shots)), shells(shells), notes(std::move(notes)), coatings(coatings) {
        }

        [[nodiscard]] data_structures::weapon_class get_class() const {
            return kind;
        }

        [[nodiscard]] int get_attack() const {
            return attack;
        }

        [[nodiscard]] int get_attack_factor() const {
            return attack_factor;
        }

        [[nodiscard]] int get_defence() const {
            return defence;
        }

        [[nodiscard]] int get_affinity() const {
            return affinity;
        }

        [[nodiscard]] const std::vector<attribute_value>& get_attributes() const {
            return attributes;
        }

        [[nodiscard]] const std::optional<weapon_sharpness>& get_sharpness() const {
            return sharpness;
        }

        [[nodiscard]] const std::optional<bowgun_stats>& get_bowgun() const {
            return bowgun;
        }

        [[nodiscard]] const std::vector<bow_shot>& get_shots() const {
            return shots;
        }

        // of a Gunlance
        [[nodiscard]] const std::optional<weapon_shells>& get_shells() const {
            return shells;
        }

        // of a Hunting Horn, ids of NOTE from the left
        [[nodiscard]] const std::vector<int>& get_notes() const {
            return notes;
        }

        [[nodiscard]] const bow_coatings& get_coatings() const {
            return coatings;
        }
    };
} // user_data

#endif //MHFU_APP_WEAPON_STATS_H
