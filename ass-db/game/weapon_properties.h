//
// The attack factor, element, sharpness, shots and bowgun values of the weapon records; what the game cannot hold throws runtime_error
//

#ifndef MHFU_ASS_DB_WEAPON_PROPERTIES_H
#define MHFU_ASS_DB_WEAPON_PROPERTIES_H

#include <cstddef>
#include <map>
#include <string>
#include <vector>

#include "game_data.h"

namespace game {
    // by weapon index, of the dual blades with two attributes; their own records hold none
    using two_attributes = std::map<int, std::vector<weapon_attribute>>;

    int read_attack_factor(const std::string& binary, int weapon_class);
    two_attributes read_two_attributes(const std::string& binary);
    // offset is of the record, the class and the index of the weapon are already read
    void read_blade_properties(const std::string& binary, std::size_t offset, const two_attributes& pairs, weapon& weapon);
    void read_ranged_properties(const std::string& binary, std::size_t offset, weapon& weapon);
    // every weapon of the table has to be a pair of dual blades
    void check_two_attributes(const two_attributes& pairs, const std::vector<weapon>& weapons);
}

#endif //MHFU_ASS_DB_WEAPON_PROPERTIES_H
