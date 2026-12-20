#include "data_bin.h"

#include <format>
#include <stdexcept>

#include "../util/bytes.h"

namespace {
    const std::string data_bin_path = "/PSP_GAME/USRDIR/DATA.BIN";
    // the index of DATA.BIN is well inside the first sectors, reading more than this is pointless
    constexpr size_t index_sectors = 18;
}

std::vector<std::uint32_t> iso::data_bin::read_index(const iso_image& image) {
    if (!image.has(data_bin_path)) {
        throw std::runtime_error("The ISO image holds no " + data_bin_path);
    }
    const iso_image::entry location = image.locate(data_bin_path);
    const std::string index = image.read_in_file(data_bin_path, 0, index_sectors * sector);
    std::vector<std::uint32_t> offsets;
    std::int64_t previous = -1;
    for (size_t position = 4; position + 4 <= index.size(); position += 4) {
        const std::uint32_t value = bytes::u32(index, position);
        if (static_cast<std::int64_t>(value) <= previous || value > location.length / sector) {
            break;
        }
        offsets.push_back(value);
        previous = value;
    }
    return offsets;
}

std::string iso::data_bin::subfile(const iso_image& image, const size_t number) {
    const std::vector<std::uint32_t> offsets = read_index(image);
    if (number + 1 >= offsets.size()) {
        throw std::runtime_error(std::format("DATA.BIN has no subfile {}", number));
    }
    const std::uint64_t start = static_cast<std::uint64_t>(offsets.at(number)) * sector;
    const size_t length = (offsets.at(number + 1) - offsets.at(number)) * sector;
    std::string content = image.read_in_file(data_bin_path, start, length);
    if (content.size() != length) {
        throw std::runtime_error(std::format("Subfile {} of DATA.BIN is shorter than its index says", number));
    }
    return content;
}
