//
// Little endian readers over a byte buffer, with bounds checks.
//

#ifndef MHFU_ASS_DB_BYTES_H
#define MHFU_ASS_DB_BYTES_H

#include <cstdint>
#include <string>

namespace bytes {
    // every reader throws instead of reading past the end, because a wrong offset must not read garbage
    unsigned char u8(const std::string& data, size_t offset);
    int s8(const std::string& data, size_t offset);
    std::uint16_t u16(const std::string& data, size_t offset);
    std::uint32_t u32(const std::string& data, size_t offset);

    bool fits(const std::string& data, size_t offset, size_t length);

    // The text archive is mostly UTF-8, a few strings are not. Those are read as latin-1, so that
    // the output stays valid UTF-8 for the database.
    std::string to_utf8(const std::string& raw);
}

#endif //MHFU_ASS_DB_BYTES_H
