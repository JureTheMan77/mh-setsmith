#ifndef SETSMITH_OWNED_ITEM_H
#define SETSMITH_OWNED_ITEM_H

#include <optional>
#include <string>
#include <utility>

#include <QColor>

#include "owned_kind.h"
#include "shown_gear.h"
#include "data_structures/bowgun_state.h"
#include "data_structures/weapon_class.h"

// the most of a material or decoration the player can set, a full item box and pouch hold less
inline constexpr int HIGHEST_COUNT = 99999;

// one row of the owned page: what the game data says of it and what the hunter has
class owned_item {
private:
    //// these fields cannot be changed
    owned_kind kind;
    std::string name;
    std::string folded_name;
    long order; // the order of the game
    int recipes; // recipes and armor upgrades that need a material
    int number; // the item icon of a material, ARMOR_PIECES.TYPE of a piece, RANGED of a weapon
    QColor colour;
    int highest_level; // of a piece
    std::optional<data_structures::weapon_class> weapon_class; // of a weapon
    shown_thing thing; // for the tip of the key materials
    ////
    int count = 0; // of a material, of a decoration in the box and pouch
    int attached = 0; // of a decoration, in the equipment
    bool owned = false; // of a piece or weapon
    int level = 0; // of a piece, as the save keeps it
    std::optional<data_structures::bowgun_state> bowgun; // of a bowgun

public:
    owned_item(const owned_kind kind, std::string name, std::string folded_name, const long order, const int recipes, const int number, const QColor& colour,
               const int highest_level, const std::optional<data_structures::weapon_class> weapon_class, const shown_thing& thing)
        : kind(kind), name(std::move(name)), folded_name(std::move(folded_name)), order(order), recipes(recipes), number(number), colour(colour), highest_level(highest_level),
          weapon_class(weapon_class), thing(thing) {
    }

    [[nodiscard]] const shown_thing& get_thing() const {
        return thing;
    }

    [[nodiscard]] owned_kind get_kind() const {
        return kind;
    }

    [[nodiscard]] const std::string& get_name() const {
        return name;
    }

    [[nodiscard]] const std::string& get_folded_name() const {
        return folded_name;
    }

    [[nodiscard]] long get_order() const {
        return order;
    }

    [[nodiscard]] int get_recipes() const {
        return recipes;
    }

    [[nodiscard]] int get_number() const {
        return number;
    }

    [[nodiscard]] const QColor& get_colour() const {
        return colour;
    }

    [[nodiscard]] int get_highest_level() const {
        return highest_level;
    }

    [[nodiscard]] std::optional<data_structures::weapon_class> get_weapon_class() const {
        return weapon_class;
    }

    [[nodiscard]] bool is_bowgun() const {
        return weapon_class && data_structures::is_bowgun(*weapon_class);
    }

    [[nodiscard]] int get_count() const {
        return count;
    }

    [[nodiscard]] int get_attached() const {
        return attached;
    }

    [[nodiscard]] bool is_owned() const {
        switch (kind) {
            case owned_kind::material: return count > 0;
            case owned_kind::decoration: return count > 0 || attached > 0;
            default: return owned;
        }
    }

    [[nodiscard]] int get_level() const {
        return level;
    }

    [[nodiscard]] const std::optional<data_structures::bowgun_state>& get_bowgun() const {
        return bowgun;
    }

    void set_count(const int value) {
        count = value;
    }

    void set_attached(const int value) {
        attached = value;
    }

    void set_owned(const bool value) {
        owned = value;
        if (owned && is_bowgun() && !bowgun.has_value()) {
            bowgun = data_structures::bowgun_state();
        }
    }

    void set_level(const int value) {
        level = value;
    }

    void set_bowgun(std::optional<data_structures::bowgun_state> value) {
        bowgun = std::move(value);
    }
};

#endif //SETSMITH_OWNED_ITEM_H
