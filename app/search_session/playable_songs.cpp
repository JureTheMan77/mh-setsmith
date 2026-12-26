#include "playable_songs.h"

#include <algorithm>
#include <iterator>

#include "damage/song_effects.h"

namespace user_data {
    std::vector<song> playable_songs(const std::vector<int>& notes, const std::vector<song>& all) {
        std::vector<song> out;
        std::ranges::copy_if(all, std::back_inserter(out), [&notes](const song& one) { return can_play(notes, one); });
        std::ranges::stable_sort(out, {}, &song::get_effect);
        return out;
    }
} // user_data
