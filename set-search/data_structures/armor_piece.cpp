//
// Created by jure on 20. 02. 26.
//

#include "armor_piece.h"

int data_structures::armor_piece::get_skill_points_of_skill(const int skill_id) const {
    return skills_with_points.contains(skill_id) ? skills_with_points.at(skill_id) : 0;
}

int data_structures::armor_piece::has_torso_inc(const int torso_inc_skill_id) const {
    return skills_with_points.contains(torso_inc_skill_id) ? 1 : 0;
}
