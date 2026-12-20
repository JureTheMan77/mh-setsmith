//
// Created by jure on 21. 02. 26.
//

#ifndef MHFU_SET_SEARCH_ARMOR_SET_H
#define MHFU_SET_SEARCH_ARMOR_SET_H
#include <compare>
#include <map>
#include <memory>
#include <string>
#include <tuple>
#include <vector>

#include "armor_piece.h"
#include "decoration.h"
#include "skill_with_thresholds.h"

namespace data_structures {
    class armor_set {
    private:
        //// these fields cannot be changed
        std::shared_ptr<const armor_piece> helmet;
        std::shared_ptr<const armor_piece> plate;
        std::shared_ptr<const armor_piece> gauntlets;
        std::shared_ptr<const armor_piece> waist;
        std::shared_ptr<const armor_piece> leggings;
        ////

        //// set search fields
        int free_1_slots = 0;
        int free_2_slots = 0;
        int free_3_slots = 0;
        int weapon_decoration_slots = 0;
        // decoration, amount
        std::map<int, int> equipped_decorations;
        // in case of torso inc
        int free_plate_slots = 0;
        std::map<int, int> plate_decorations;
        ////

        //// cached values, all calculated in the constructor
        int torso_inc_factor = 1;
        int sum_defence = 0;
        int sum_fire_resistance = 0;
        int sum_thunder_resistance = 0;
        int sum_dragon_resistance = 0;
        int sum_water_resistance = 0;
        int sum_ice_resistance = 0;
        ////

        //// finalize
        std::map<int, int> sum_skill_points;
        std::vector<skill_threshold> reached_thresholds;
        // what the Defense skill adds or takes away, 0 until finalize has run
        int defence_from_skills = 0;
        // what the resistance skills add or take away, 0 until finalize has run
        int fire_resistance_from_skills = 0;
        int thunder_resistance_from_skills = 0;
        int dragon_resistance_from_skills = 0;
        int water_resistance_from_skills = 0;
        int ice_resistance_from_skills = 0;
        ////
    private:
        void calculate_cached_values(int torso_inc_skill_id);
        void calculate_free_decoration_slots();
        void increment_free_slots(int free_size);
        void add_sum_skill_points(int skill_id, int skill_points);

    public:
        // the game activates at most this many skills, in the order of the skill ids
        static constexpr int max_active_skills = 6;

        armor_set(const std::shared_ptr<const armor_piece>& helmet, const std::shared_ptr<const armor_piece>& plate, const std::shared_ptr<const armor_piece>& gauntlets, const std::shared_ptr<const armor_piece>& waist,
                  const std::shared_ptr<const armor_piece>& leggings, const int weapon_decoration_slots, const int torso_inc_skill_id)
            : helmet(helmet), plate(plate), gauntlets(gauntlets), waist(waist), leggings(leggings), weapon_decoration_slots(weapon_decoration_slots) {
            calculate_cached_values(torso_inc_skill_id);
        }

        [[nodiscard]] int sum_skill_points_of_skill(int skill_id) const;

        [[nodiscard]] bool has_space_for_any_decoration() const;

        // the skill points of every armor piece and every equipped decoration, recalculated from scratch
        void calculate_skill_points(const std::map<int, decoration>& decoration_lookup);

        void finalize(const std::map<int, skill_with_thresholds>& all_skills_with_thresholds, const std::map<int, decoration>& decoration_lookup);

        [[nodiscard]] std::string to_string(const std::map<int, decoration>& decoration_lookup) const;

        [[nodiscard]] int get_torso_inc_factor() const {
            return torso_inc_factor;
        }

        [[nodiscard]] bool has_torso_inc() const {
            return torso_inc_factor > 1;
        }

        // stable identity of the five armor pieces, used to break ties in a reproducible way
        [[nodiscard]] std::tuple<int, int, int, int, int> get_piece_ids() const {
            return {helmet->get_id(), plate->get_id(), gauntlets->get_id(), waist->get_id(), leggings->get_id()};
        }

        [[nodiscard]] const std::shared_ptr<const armor_piece>& get_helmet() const {
            return helmet;
        }

        [[nodiscard]] const std::shared_ptr<const armor_piece>& get_plate() const {
            return plate;
        }

        [[nodiscard]] const std::shared_ptr<const armor_piece>& get_gauntlets() const {
            return gauntlets;
        }

        [[nodiscard]] const std::shared_ptr<const armor_piece>& get_waist() const {
            return waist;
        }

        [[nodiscard]] const std::shared_ptr<const armor_piece>& get_leggings() const {
            return leggings;
        }

        [[nodiscard]] int get_free_1_slots() const {
            return free_1_slots;
        }

        [[nodiscard]] int get_free_2_slots() const {
            return free_2_slots;
        }

        [[nodiscard]] int get_free_3_slots() const {
            return free_3_slots;
        }

        [[nodiscard]] int get_free_plate_slots() const {
            return free_plate_slots;
        }

        [[nodiscard]] int get_weapon_decoration_slots() const {
            return weapon_decoration_slots;
        }

        // the sum of the five pieces, which is what the equipment box in the game shows
        [[nodiscard]] int get_sum_defence() const {
            return sum_defence;
        }

        // only filled by finalize
        [[nodiscard]] int get_defence_from_skills() const {
            return defence_from_skills;
        }

        // what the set is worth during a quest, and what the solutions are ranked by
        [[nodiscard]] int get_final_defence() const {
            return sum_defence + defence_from_skills;
        }

        [[nodiscard]] int get_sum_fire_resistance() const {
            return sum_fire_resistance;
        }

        // only filled by finalize
        [[nodiscard]] int get_fire_resistance_from_skills() const {
            return fire_resistance_from_skills;
        }

        [[nodiscard]] int get_final_fire_resistance() const {
            return sum_fire_resistance + fire_resistance_from_skills;
        }

        [[nodiscard]] int get_sum_thunder_resistance() const {
            return sum_thunder_resistance;
        }

        // only filled by finalize
        [[nodiscard]] int get_thunder_resistance_from_skills() const {
            return thunder_resistance_from_skills;
        }

        [[nodiscard]] int get_final_thunder_resistance() const {
            return sum_thunder_resistance + thunder_resistance_from_skills;
        }

        [[nodiscard]] int get_sum_dragon_resistance() const {
            return sum_dragon_resistance;
        }

        // only filled by finalize
        [[nodiscard]] int get_dragon_resistance_from_skills() const {
            return dragon_resistance_from_skills;
        }

        [[nodiscard]] int get_final_dragon_resistance() const {
            return sum_dragon_resistance + dragon_resistance_from_skills;
        }

        [[nodiscard]] int get_sum_water_resistance() const {
            return sum_water_resistance;
        }

        // only filled by finalize
        [[nodiscard]] int get_water_resistance_from_skills() const {
            return water_resistance_from_skills;
        }

        [[nodiscard]] int get_final_water_resistance() const {
            return sum_water_resistance + water_resistance_from_skills;
        }

        [[nodiscard]] int get_sum_ice_resistance() const {
            return sum_ice_resistance;
        }

        // only filled by finalize
        [[nodiscard]] int get_ice_resistance_from_skills() const {
            return ice_resistance_from_skills;
        }

        [[nodiscard]] int get_final_ice_resistance() const {
            return sum_ice_resistance + ice_resistance_from_skills;
        }

        [[nodiscard]] const std::map<int, int>& get_equipped_decorations() const {
            return equipped_decorations;
        }

        [[nodiscard]] const std::map<int, int>& get_plate_decorations() const {
            return plate_decorations;
        }

        [[nodiscard]] const std::map<int, int>& get_sum_skill_points() const {
            return sum_skill_points;
        }

        // only filled by finalize
        [[nodiscard]] const std::vector<skill_threshold>& get_reached_thresholds() const {
            return reached_thresholds;
        }

        void set_free_1_slots(const int free_1_slots_arg) {
            this->free_1_slots = free_1_slots_arg;
        }

        void set_free_2_slots(const int free_2_slots_arg) {
            this->free_2_slots = free_2_slots_arg;
        }

        void set_free_3_slots(const int free_3_slots_arg) {
            this->free_3_slots = free_3_slots_arg;
        }

        void set_free_plate_slots(const int free_plate_slots_arg) {
            this->free_plate_slots = free_plate_slots_arg;
        }

        void set_equipped_decorations(const std::map<int, int>& equipped_decorations_arg) {
            this->equipped_decorations = equipped_decorations_arg;
        }

        void set_plate_decorations(const std::map<int, int>& plate_decorations_arg) {
            this->plate_decorations = plate_decorations_arg;
        }
    };

    /**
     * a total order, so that the selected solutions do not depend on thread scheduling
     * a < b means a is the worse solution and is the first one dropped
     * higher final defence wins, ties are broken by armor piece ids and then by the equipped decorations
     * the final defence counts the Defense skill, so a set with a penalty ranks where it belongs
     */
    inline std::weak_ordering operator<=>(const armor_set& a, const armor_set& b) {
        if (const auto by_defence = a.get_final_defence() <=> b.get_final_defence(); by_defence != 0) {
            return by_defence;
        }
        if (const auto by_pieces = b.get_piece_ids() <=> a.get_piece_ids(); by_pieces != 0) {
            return by_pieces;
        }
        if (const auto by_decorations = b.get_equipped_decorations() <=> a.get_equipped_decorations(); by_decorations != 0) {
            return by_decorations;
        }
        return b.get_plate_decorations() <=> a.get_plate_decorations();
    }
} // data_structures

#endif //MHFU_SET_SEARCH_ARMOR_SET_H
