//
// DATA.BIN of the game: an archive whose index is an array of 32 bit offsets in sectors.
//
// The index runs while the offsets grow and stay inside the file. Its own first entry is skipped,
// so subfile n starts at entry n + 1 and ends where subfile n + 1 starts.
//

#ifndef MHFU_ASS_DB_DATA_BIN_H
#define MHFU_ASS_DB_DATA_BIN_H

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "iso_image.h"

namespace iso {
    class data_bin {
    public:
        // the whole content of one subfile, padded to full sectors
        [[nodiscard]] static std::string subfile(const iso_image& image, size_t number);

    private:
        // the offsets of the index, in sectors
        [[nodiscard]] static std::vector<std::uint32_t> read_index(const iso_image& image);
    };
}

#endif //MHFU_ASS_DB_DATA_BIN_H
