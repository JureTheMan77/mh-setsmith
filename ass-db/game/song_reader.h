//
// The notes and songs of the hunting horns, from the EBOOT and the overlay game_task.
//

#ifndef MHFU_ASS_DB_SONG_READER_H
#define MHFU_ASS_DB_SONG_READER_H

#include <array>
#include <string>
#include <vector>

#include "loaded_module.h"
#include "song.h"

namespace game {
    // of the notes 1 to 7, 0xRRGGBB
    [[nodiscard]] std::vector<int> read_note_colours(const loaded_module& eboot);

    // the three notes of a horn by the row its record names
    [[nodiscard]] std::array<int, 3> read_horn_notes(const loaded_module& eboot, int row);

    // texts is the section of the quest text archive the songs are announced from
    [[nodiscard]] std::vector<song> read_songs(const loaded_module& eboot, const loaded_module& task, const std::vector<std::string>& texts);
}

#endif //MHFU_ASS_DB_SONG_READER_H
