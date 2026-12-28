//
// A program of the game, the EBOOT or an overlay, read by the addresses its code uses.
//

#ifndef MHFU_ASS_DB_LOADED_MODULE_H
#define MHFU_ASS_DB_LOADED_MODULE_H

#include <cstddef>
#include <cstdint>
#include <string>

namespace game {
    class loaded_module {
    private:
        //// these fields cannot be changed
        std::string bytes;
        std::uint32_t load_address;
        ////

        loaded_module(std::string bytes, std::uint32_t load_address);

        [[nodiscard]] std::size_t offset_of(std::uint32_t address, std::size_t length) const;

    public:
        [[nodiscard]] static loaded_module eboot(std::string bytes);

        // runtime_error when the bytes are not the overlay of this name and address
        [[nodiscard]] static loaded_module overlay(std::string bytes, const std::string& name, std::uint32_t load_address);

        [[nodiscard]] const std::string& get_bytes() const { return bytes; }
        [[nodiscard]] std::uint32_t get_address() const { return load_address; }

        // every reader throws runtime_error outside the module
        [[nodiscard]] int u8(std::uint32_t address) const;
        [[nodiscard]] int s16(std::uint32_t address) const;
        [[nodiscard]] int u16(std::uint32_t address) const;
        [[nodiscard]] std::uint32_t u32(std::uint32_t address) const;
        [[nodiscard]] float f32(std::uint32_t address) const;
    };
}

#endif //MHFU_ASS_DB_LOADED_MODULE_H
