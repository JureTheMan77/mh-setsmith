//
// what the window finds where the game data should be
//

#ifndef MHFU_APP_GAME_DATA_STATE_H
#define MHFU_APP_GAME_DATA_STATE_H

namespace game_data_status {
    enum class game_data_state {
        // no file, the first run
        missing,
        // not SQLite or cut short, treated as missing
        unreadable,
        // written by an import of another structure version
        other_schema,
        ready
    };
}

#endif //MHFU_APP_GAME_DATA_STATE_H
