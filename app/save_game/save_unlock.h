//
// Unlocking MHP2NDG.BIN with the keys setsmith-import read from the game:
// the western keys first, then the Japanese ones, the SHA1 at the end tells which fit.
//

#ifndef MHFU_APP_SAVE_UNLOCK_H
#define MHFU_APP_SAVE_UNLOCK_H

#include <filesystem>
#include <string>

#include "search_session/save_cipher_data.h"
#include "unlocked_save.h"

namespace save_game {
    // the whole file, save_error unreadable when it cannot be read
    [[nodiscard]] std::string read_file(const std::filesystem::path& path);

    // save_error not_a_save for a file of the wrong length, damaged when no region's keys fit
    [[nodiscard]] unlocked_save unlock(const std::string& file, const user_data::save_cipher_data& cipher);
}

#endif //MHFU_APP_SAVE_UNLOCK_H
