#include "iso_image.h"

#include <stdexcept>

#include "../util/bytes.h"
#include "iso_error.h"
#include "common/string_tools.h"

iso::iso_image::iso_image(const std::filesystem::path& path) : image_path(path), stream(path, std::ios::binary) {
    if (!stream) {
        throw iso_error(iso_error::reason::cannot_open, "Cannot open ISO image: " + util::string_tools::path_text(path));
    }
    const std::string volume = volume_descriptor();
    // the root directory record sits at offset 156 of the primary volume descriptor
    collect(bytes::u32(volume, 156 + 2), bytes::u32(volume, 156 + 10), "");
}

std::string iso::iso_image::read(const std::uint64_t offset, const size_t length) const {
    stream.clear();
    stream.seekg(static_cast<std::streamoff>(offset));
    std::string buffer(length, '\0');
    stream.read(buffer.data(), static_cast<std::streamsize>(length));
    buffer.resize(static_cast<size_t>(stream.gcount()));
    return buffer;
}

std::string iso::iso_image::volume_descriptor() const {
    for (int index = 16; index < 24; index++) {
        const std::string block = read(static_cast<std::uint64_t>(index) * sector, sector);
        if (block.size() == sector && block.compare(1, 5, "CD001") == 0 && bytes::u8(block, 0) == 1) {
            return block;
        }
    }
    throw iso_error(iso_error::reason::not_iso, "Not an ISO 9660 image, there is no primary volume descriptor: " + util::string_tools::path_text(image_path));
}

void iso::iso_image::collect(const std::uint32_t extent, const std::uint32_t length, const std::string& path) {
    const size_t rounded = (length + sector - 1) / sector * sector;
    const std::string data = read(static_cast<std::uint64_t>(extent) * sector, rounded);
    size_t offset = 0;
    while (offset < length) {
        const size_t size = bytes::u8(data, offset);
        if (size == 0) {
            // the rest of this sector is padding
            offset = (offset / sector + 1) * sector;
            continue;
        }
        const std::uint32_t child_extent = bytes::u32(data, offset + 2);
        const std::uint32_t child_length = bytes::u32(data, offset + 10);
        const size_t name_length = bytes::u8(data, offset + 32);
        const std::string name = data.substr(offset + 33, name_length);
        // the two one byte names are the entries for this directory and its parent
        if (name != std::string(1, '\0') && name != std::string(1, '\1')) {
            const std::string full = path + "/" + name.substr(0, name.find(';'));
            if (bytes::u8(data, offset + 25) & 2) {
                collect(child_extent, child_length, full);
            }
            else {
                entries.emplace(full, entry{child_extent, child_length});
            }
        }
        offset += size;
    }
}

bool iso::iso_image::has(const std::string& path) const {
    return entries.find(path) != entries.end();
}

iso::iso_image::entry iso::iso_image::locate(const std::string& path) const {
    const auto found = entries.find(path);
    if (found == entries.end()) {
        throw std::runtime_error("The ISO image holds no " + path);
    }
    return found->second;
}

std::string iso::iso_image::file(const std::string& path) const {
    const entry found = locate(path);
    return read(static_cast<std::uint64_t>(found.extent) * sector, found.length);
}

std::string iso::iso_image::read_in_file(const std::string& path, const std::uint64_t offset, const size_t length) const {
    const entry found = locate(path);
    if (offset + length > found.length) {
        throw std::out_of_range("Reading past the end of " + path);
    }
    return read(static_cast<std::uint64_t>(found.extent) * sector + offset, length);
}
