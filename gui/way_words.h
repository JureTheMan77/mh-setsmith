//
// The words for the ways to a piece, a decoration or a weapon.
//

#ifndef SETSMITH_WAY_WORDS_H
#define SETSMITH_WAY_WORDS_H

#include <cstddef>

#include <QString>

#include "data_structures/weapon_tree.h"
#include "search_session/cost_row.h"
#include "search_session/item_combination.h"
#include "search_session/loaded_game.h"

namespace way_words {
    // the name the game gives the list of weapons drawn for a stone
    [[nodiscard]] QString draw_name();

    // "forge" as part of a sentence, a draw as its stone and chance; an upgrade starts no way and throws
    [[nodiscard]] QString start_text(const data_structures::weapon_tree& weapons, int weapon_id, data_structures::step_kind kind);
    // the same alone: "Forge"
    [[nodiscard]] QString start_name(const data_structures::weapon_tree& weapons, int weapon_id, data_structures::step_kind kind);

    // "Forge 2", "Recipe 1" or "from Bone Blade, forge, 8 steps"; the number tells apart ways of one kind
    [[nodiscard]] QString option_name(const data_structures::weapon_tree& weapons, const user_data::cost_row& row, std::size_t index);

    // how many a combination makes, 3 or 1–3
    [[nodiscard]] QString made_amount(const user_data::item_combination& one);

    // "After" the quest that opens the last recipes
    [[nodiscard]] QString after_last_quest(const user_data::loaded_game& game);
}

#endif //SETSMITH_WAY_WORDS_H
