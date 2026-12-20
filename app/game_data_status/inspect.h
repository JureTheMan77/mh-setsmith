//
// Looking at the game data file without keeping it open, so an import can replace it right after.
//

#ifndef MHFU_APP_INSPECT_H
#define MHFU_APP_INSPECT_H
#include <filesystem>

#include "game_data_summary.h"

namespace game_data_status {
    // never throws, whatever is wrong with the file becomes the state
    [[nodiscard]] game_data_summary inspect(const std::filesystem::path& file);
}

#endif //MHFU_APP_INSPECT_H
