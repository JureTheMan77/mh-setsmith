//
// Just enough ISO 9660 to find the two files of the game that hold data.
//

#ifndef MHFU_ASS_DB_ISO_IMAGE_H
#define MHFU_ASS_DB_ISO_IMAGE_H

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>

namespace iso {
    constexpr size_t sector = 2048;

    class iso_image {
    public:
        struct entry {
            std::uint32_t extent;
            std::uint32_t length;
        };

        explicit iso_image(const std::filesystem::path& path);

        std::string read(std::uint64_t offset, size_t length) const;

        // the whole content of a file, for example /PSP_GAME/SYSDIR/EBOOT.BIN
        std::string file(const std::string& path) const;

        // part of a file, because DATA.BIN is far too big to read whole
        std::string read_in_file(const std::string& path, std::uint64_t offset, size_t length) const;

        entry locate(const std::string& path) const;

        bool has(const std::string& path) const;

        const std::filesystem::path& path() const { return image_path; }

    private:
        std::filesystem::path image_path;
        // read moves the file position, which is why the stream is mutable in an otherwise const class
        mutable std::ifstream stream;
        std::map<std::string, entry> entries;

        std::string volume_descriptor() const;
        void collect(std::uint32_t extent, std::uint32_t length, const std::string& path);
    };
}

#endif //MHFU_ASS_DB_ISO_IMAGE_H
