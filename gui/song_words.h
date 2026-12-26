//
// The notes and songs of a hunting horn for its tooltip, the same in Choose Weapon and on a card
//

#ifndef SETSMITH_SONG_WORDS_H
#define SETSMITH_SONG_WORDS_H

#include <optional>

#include "search_session/loaded_game.h"
#include "shown_gear.h"

// nothing for a weapon without notes
[[nodiscard]] std::optional<shown_songs> songs_of(const user_data::loaded_game& game, int weapon_id);

#endif //SETSMITH_SONG_WORDS_H
