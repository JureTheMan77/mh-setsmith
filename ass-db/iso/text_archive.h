//
// A text archive of the game, a subfile of DATA.BIN (see data_bin.h). Subfile 14 holds the names the game prints.
//
// It starts with an array of section offsets, and every section
// starts with an array of pointers whose first element is at the same time the length of that array.
//

#ifndef MHFU_ASS_DB_TEXT_ARCHIVE_H
#define MHFU_ASS_DB_TEXT_ARCHIVE_H

#include <cstdint>
#include <string>
#include <vector>

#include "iso_image.h"

namespace iso {
    class text_archive {
    public:
        // subfile 14, the one with the names
        static text_archive from_iso(const iso_image& image);
        static text_archive from_iso(const iso_image& image, size_t subfile);

        // every string of one section, in archive order
        std::vector<std::string> strings(size_t section) const;

    private:
        explicit text_archive(std::string bytes);

        std::string data;
        std::vector<std::uint32_t> sections;
    };
}

#endif //MHFU_ASS_DB_TEXT_ARCHIVE_H
