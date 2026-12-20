//
// Created by jure on 20. 02. 26.
//

#ifndef MHFU_SET_SEARCH_ARMORPIECE_H
#define MHFU_SET_SEARCH_ARMORPIECE_H
#include <map>
#include <memory>
#include <string>
#include <utility>

#include "armor_piece_type.h"

namespace data_structures {
    class armor_piece {
    private:
        //// these fields cannot be changed
        int id;
        armor_piece_type type;
        std::string name;
        int defence = 0;
        int fire_resistance = 0;
        int thunder_resistance = 0;
        int dragon_resistance = 0;
        int water_resistance = 0;
        int ice_resistance = 0;
        int decoration_slots = 0;
        std::map<int, int> skills_with_points;
        ////
    public:
        armor_piece(const int id, const int type_id, std::string name, const int defence, const int fire_resistance, const int thunder_resistance, const int dragon_resistance,
                    const int water_resistance, const int ice_resistance, const int decoration_slots)
            : id(id), type(get_armor_piece_type(type_id)), name(std::move(name)), defence(defence), fire_resistance(fire_resistance), thunder_resistance(thunder_resistance),
              dragon_resistance(dragon_resistance), water_resistance(water_resistance), ice_resistance(ice_resistance), decoration_slots(decoration_slots) {
        }

        armor_piece(const int id, const int type_id, std::string name, const int defence, const int fire_resistance, const int thunder_resistance, const int dragon_resistance,
                    const int water_resistance, const int ice_resistance, const int decoration_slots, std::map<int, int> skills_with_points)
            : id(id), type(get_armor_piece_type(type_id)), name(std::move(name)), defence(defence), fire_resistance(fire_resistance), thunder_resistance(thunder_resistance),
              dragon_resistance(dragon_resistance), water_resistance(water_resistance), ice_resistance(ice_resistance), decoration_slots(decoration_slots),
              skills_with_points(std::move(skills_with_points)) {
        }

        [[nodiscard]] int get_skill_points_of_skill(int skill_id) const;

        [[nodiscard]] int has_torso_inc(int torso_inc_skill_id) const;

        [[nodiscard]] int get_id() const {
            return id;
        }

        [[nodiscard]] armor_piece_type get_type() const {
            return type;
        }

        [[nodiscard]] const std::string& get_name() const {
            return name;
        }

        [[nodiscard]] int get_defence() const {
            return defence;
        }

        [[nodiscard]] int get_fire_resistance() const {
            return fire_resistance;
        }

        [[nodiscard]] int get_thunder_resistance() const {
            return thunder_resistance;
        }

        [[nodiscard]] int get_dragon_resistance() const {
            return dragon_resistance;
        }

        [[nodiscard]] int get_water_resistance() const {
            return water_resistance;
        }

        [[nodiscard]] int get_ice_resistance() const {
            return ice_resistance;
        }

        [[nodiscard]] int get_decoration_slots() const {
            return decoration_slots;
        }

        [[nodiscard]] const std::map<int, int>& get_skills_with_points() const {
            return skills_with_points;
        }
    };
}


#endif //MHFU_SET_SEARCH_ARMORPIECE_H
