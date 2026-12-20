//
// Created by jure on 21. 02. 26.
//

#ifndef MHFU_SET_SEARCH_ARMOR_PIECE_TYPE_H
#define MHFU_SET_SEARCH_ARMOR_PIECE_TYPE_H
#include <string>

namespace data_structures {
    enum class armor_piece_type {
        HELMET,
        PLATE,
        GAUNTLETS,
        WAIST,
        LEGGINGS
    };

    armor_piece_type get_armor_piece_type(const std::string& type);
    armor_piece_type get_armor_piece_type(int id);
    std::string armor_piece_type_to_string(armor_piece_type type);
} // data_structures

#endif //MHFU_SET_SEARCH_ARMOR_PIECE_TYPE_H
