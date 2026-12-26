#include "text_archive.h"

#include <format>
#include <stdexcept>

#include "data_bin.h"
#include "../util/bytes.h"

namespace {
    // subfile of DATA.BIN that holds the names
    constexpr size_t text_subfile = 14;
}

iso::text_archive::text_archive(std::string bytes) : data(std::move(bytes)) {
    const std::uint32_t count = bytes::u32(data, 0);
    for (std::uint32_t index = 0; index <= count; index++) {
        sections.push_back(bytes::u32(data, 4 + index * 4));
    }
}

iso::text_archive iso::text_archive::from_iso(const iso_image& image) {
    return from_iso(image, text_subfile);
}

iso::text_archive iso::text_archive::from_iso(const iso_image& image, const size_t subfile) {
    return text_archive(data_bin::subfile(image, subfile));
}

std::vector<std::string> iso::text_archive::strings(const size_t section) const {
    if (section >= sections.size()) {
        throw std::out_of_range(std::format("The text archive has no section {}", section));
    }
    const size_t start = sections.at(section);
    const std::uint32_t first = bytes::u32(data, start);
    std::vector<std::string> out;
    for (std::uint32_t position = 0; position < first; position += 4) {
        const std::uint32_t pointer = bytes::u32(data, start + position);
        if (pointer == 0xFFFFFFFF) {
            break;
        }
        const size_t at = start + pointer;
        const size_t end = data.find('\0', at);
        if (end == std::string::npos) {
            throw std::runtime_error(std::format("Unterminated string in text archive section {}", section));
        }
        out.push_back(bytes::to_utf8(data.substr(at, end - at)));
    }
    return out;
}
