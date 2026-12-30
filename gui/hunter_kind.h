//
// What a search is for: a weapon of the game, or any weapon of a kind of hunter
//

#ifndef SETSMITH_HUNTER_KIND_H
#define SETSMITH_HUNTER_KIND_H

#include <variant>

#include <QString>

#include "data_structures/weapon_class.h"

enum class hunter_kind { blademaster, gunner };

inline constexpr int HUNTER_KINDS = 2;

// the id of a weapon, or the kind alone
using weapon_pick = std::variant<int, hunter_kind>;

[[nodiscard]] inline QString hunter_kind_name(const hunter_kind kind) {
    return kind == hunter_kind::blademaster ? qtTrId("hunter.blademaster") : qtTrId("hunter.gunner");
}

// the class whose icon stands for the kind
[[nodiscard]] constexpr data_structures::weapon_class icon_class_of(const hunter_kind kind) {
    return kind == hunter_kind::blademaster ? data_structures::weapon_class::great_sword : data_structures::weapon_class::bow;
}

#endif //SETSMITH_HUNTER_KIND_H
