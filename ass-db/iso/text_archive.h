//
// The text archive of the game: subfile 14 of DATA.BIN (see data_bin.h).
//
// It holds the names the game prints. It starts with an array of section offsets, and every section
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
        static text_archive from_iso(const iso_image& image);

        // every string of one section, in archive order
        std::vector<std::string> strings(size_t section) const;

        size_t section_count() const { return sections.empty() ? 0 : sections.size() - 1; }

    private:
        explicit text_archive(std::string bytes);

        std::string data;
        std::vector<std::uint32_t> sections;
    };
}

#endif //MHFU_ASS_DB_TEXT_ARCHIVE_H
