#include "bytes.h"

#include <format>
#include <stdexcept>

#include "common/string_tools.h"

namespace {
    void require(const std::string& data, const size_t offset, const size_t length) {
        if (offset + length > data.size()) {
            throw std::out_of_range(std::format("Reading {} bytes at offset {} goes past the end of a {} byte buffer", length, offset, data.size()));
        }
    }
}

unsigned char bytes::u8(const std::string& data, const size_t offset) {
    require(data, offset, 1);
    return static_cast<unsigned char>(data[offset]);
}

int bytes::s8(const std::string& data, const size_t offset) {
    const unsigned char value = u8(data, offset);
    return value > 127 ? static_cast<int>(value) - 256 : value;
}

std::uint16_t bytes::u16(const std::string& data, const size_t offset) {
    require(data, offset, 2);
    return static_cast<std::uint16_t>(static_cast<unsigned char>(data[offset]) | static_cast<unsigned char>(data[offset + 1]) << 8);
}

std::uint32_t bytes::u32(const std::string& data, const size_t offset) {
    require(data, offset, 4);
    return static_cast<std::uint32_t>(static_cast<unsigned char>(data[offset])) | static_cast<std::uint32_t>(static_cast<unsigned char>(data[offset + 1])) << 8 | static_cast<std::uint32_t>(static_cast<unsigned char>(data[offset + 2])) << 16 |
           static_cast<std::uint32_t>(static_cast<unsigned char>(data[offset + 3])) << 24;
}

bool bytes::fits(const std::string& data, const size_t offset, const size_t length) {
    return offset + length <= data.size();
}

std::string bytes::to_utf8(const std::string& raw) {
    if (util::string_tools::is_valid_utf8(raw)) {
        return raw;
    }
    std::string out;
    for (const char character : raw) {
        util::string_tools::append_utf8(out, static_cast<unsigned char>(character));
    }
    return out;
}
