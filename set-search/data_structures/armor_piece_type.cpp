//
// Created by jure on 21. 02. 26.
//

#include "armor_piece_type.h"

#include <format>
#include <stdexcept>

data_structures::armor_piece_type data_structures::get_armor_piece_type(const std::string& type) {
    if (type == "Helmet") {
        return armor_piece_type::HELMET;
    }
    else if (type == "Plate") {
        return armor_piece_type::PLATE;
    }
    else if (type == "Gauntlets") {
        return armor_piece_type::GAUNTLETS;
    }
    else if (type == "Waist") {
        return armor_piece_type::WAIST;
    }
    else if (type == "Leggings") {
        return armor_piece_type::LEGGINGS;
    }
    else {
        throw std::invalid_argument("Invalid argument: " + type);
    }
}

data_structures::armor_piece_type data_structures::get_armor_piece_type(const int id) {
    switch (id) {
    case 1:
        return armor_piece_type::HELMET;
    case 2:
        return armor_piece_type::PLATE;
    case 3:
        return armor_piece_type::GAUNTLETS;
    case 4:
        return armor_piece_type::WAIST;
    case 5:
        return armor_piece_type::LEGGINGS;
    default:
        throw std::invalid_argument(std::format("Invalid argument: {}", id));
    }
}

std::string data_structures::armor_piece_type_to_string(const armor_piece_type type) {
    switch (type) {
    case armor_piece_type::HELMET:
        return "Helmet";
    case armor_piece_type::PLATE:
        return "Plate";
    case armor_piece_type::GAUNTLETS:
        return "Gauntlets";
    case armor_piece_type::WAIST:
        return "Waist";
    case armor_piece_type::LEGGINGS:
        return "Leggings";
    default:
        throw std::invalid_argument("Invalid argument");
    }
}
