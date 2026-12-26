//
// A song of the hunting horns.
//

#ifndef MHFU_ASS_DB_SONG_H
#define MHFU_ASS_DB_SONG_H

#include <string>
#include <vector>

namespace game {
    struct song {
        int effect; // as the game counts them, several songs can have the same one
        std::string name; // of the effect
        std::vector<int> notes; // 1 to 7 as they are played
    };
}

#endif //MHFU_ASS_DB_SONG_H
