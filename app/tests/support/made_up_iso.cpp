#include "made_up_iso.h"

#include <cstdint>
#include <fstream>
#include <string>

namespace {
    constexpr std::size_t SECTOR = 2048;
    constexpr std::uint32_t ROOT_SECTOR = 18;

    void put_u32(std::string& data, const std::size_t offset, const std::uint32_t value) {
        for (int index = 0; index < 4; index++) {
            data[offset + static_cast<std::size_t>(index)] = static_cast<char>((value >> (8 * index)) & 0xFF);
        }
    }

    // a directory record of 34 bytes with a one byte name
    void put_directory(std::string& data, const std::size_t offset, const char name) {
        data[offset] = 34;
        put_u32(data, offset + 2, ROOT_SECTOR);
        put_u32(data, offset + 10, SECTOR);
        data[offset + 25] = 2;
        data[offset + 32] = 1;
        data[offset + 33] = name;
    }
}

namespace test_support {
    void write_made_up_iso(const std::filesystem::path& file) {
        std::string image((ROOT_SECTOR + 1) * SECTOR, '\0');
        const std::size_t primary = 16 * SECTOR;
        image[primary] = 1;
        image.replace(primary + 1, 5, "CD001");
        put_directory(image, primary + 156, '\0');
        const std::size_t terminator = 17 * SECTOR;
        image[terminator] = static_cast<char>(255);
        image.replace(terminator + 1, 5, "CD001");
        put_directory(image, ROOT_SECTOR * SECTOR, '\0');
        put_directory(image, ROOT_SECTOR * SECTOR + 34, '\1');
        std::ofstream(file, std::ios::binary) << image;
    }
}
