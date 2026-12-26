//
// What the songs of a hunting horn do for the damage.
//

#ifndef MHFU_APP_SONG_EFFECTS_H
#define MHFU_APP_SONG_EFFECTS_H

#include <set>
#include <vector>

#include "attacker.h"
#include "damage_split.h"
#include "move_book.h"

namespace user_data {
    // the numbers of the game
    namespace song_effect {
        inline constexpr int movement = 0; // played twice it is ESP
        inline constexpr int attack_low = 1;
        inline constexpr int attack_high = 2;
        inline constexpr int element = 30;
    }

    // whether the horn has every note of the song
    [[nodiscard]] bool can_play(const std::vector<int>& notes, const song& one);

    // the effects the horn has that change the damage, of two for the attack the better one
    [[nodiscard]] std::set<int> song_effects(const attacker& weapon, const move_book& book);

    // the weapon while the songs last, each played twice
    [[nodiscard]] attacker with_songs(const attacker& weapon, const std::set<int>& effects, const move_book& book);

    // the damage of the weapon with songs, what they add on a line of its own
    [[nodiscard]] damage_split split_songs(const damage_split& damage, const attacker& without, const attacker& with);
} // user_data

#endif //MHFU_APP_SONG_EFFECTS_H
