//
// The songs a hunting horn has the notes for.
//

#ifndef MHFU_APP_PLAYABLE_SONGS_H
#define MHFU_APP_PLAYABLE_SONGS_H

#include <vector>

#include "damage/song.h"

namespace user_data {
    // of all, by their effect; notes are ids of NOTE
    [[nodiscard]] std::vector<song> playable_songs(const std::vector<int>& notes, const std::vector<song>& all);
} // user_data

#endif //MHFU_APP_PLAYABLE_SONGS_H
