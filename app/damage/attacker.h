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
#include "search_session/bow_coatings.h"
#include "search_session/bow_shot.h"
#include "search_session/bowgun_stats.h"
#include "search_session/weapon_sharpness.h"
#include "search_session/weapon_shells.h"
#include "shell_deviation.h"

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
        std::vector<bow_shot> shots;
        bow_coatings coatings;
        std::optional<bowgun_stats> gun;
        bool silencer = false;
        bool shield = false;
        bool close_coating = false;
        std::optional<int> defence{};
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

        // of the arrows, the bowgun already counts it
        [[nodiscard]] shell_deviation get_deviation() const {
            return deviation_with(thresholds);
        }

        // of a Gunlance
        [[nodiscard]] const std::optional<weapon_shells>& get_shells() const {
            return shells;
        }

        // of a Hunting Horn, ids of NOTE from the left
        [[nodiscard]] const std::vector<int>& get_notes() const {
            return notes;
        }

        // of a bow by charge, with the one of Capacity Up
        [[nodiscard]] const std::vector<bow_shot>& get_shots() const {
            return shots;
        }

        [[nodiscard]] const bow_coatings& get_coatings() const {
            return coatings;
        }

        // of a bowgun
        [[nodiscard]] const std::optional<bowgun_stats>& get_gun() const {
            return gun;
        }

        [[nodiscard]] bool has_silencer() const {
            return silencer;
        }

        // of a Heavy Bowgun, the other shields belong to their class
        [[nodiscard]] bool has_shield() const {
            return shield;
        }

        // whether the hunter goes near enough for Close Range Coating
        [[nodiscard]] bool uses_close_coating() const {
            return close_coating;
        }

        // of the hunter, none when nobody knows the armor, then the health it loses costs nothing
        [[nodiscard]] std::optional<int> get_defence() const {
            return defence;
        }

        [[nodiscard]] attacker with_defence(const std::optional<int> whole) const {
            attacker out = *this;
            out.defence = whole;
            return out;
        }

        [[nodiscard]] attacker with_close_coating(const bool uses) const {
            attacker out = *this;
            out.close_coating = uses;
            return out;
        }

        [[nodiscard]] attacker with_attack(const int other) const {
            attacker out = *this;
            out.attack = other;
            return out;
        }

        [[nodiscard]] attacker with_bow(std::vector<bow_shot> its_shots, const bow_coatings& its_coatings) const {
            attacker out = *this;
            out.shots = std::move(its_shots);
            out.coatings = its_coatings;
            return out;
        }

        [[nodiscard]] attacker with_gun(const bowgun_stats& its_gun, const bool its_silencer, const bool its_shield = false) const {
            attacker out = *this;
            out.gun = its_gun;
            out.silencer = its_silencer;
            out.shield = its_shield;
            return out;
        }
    };
} // user_data

#endif //MHFU_APP_ATTACKER_H
