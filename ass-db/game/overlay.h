//
// One overlay module of the game, read by the addresses its code uses.
//

#ifndef MHFU_ASS_DB_OVERLAY_H
#define MHFU_ASS_DB_OVERLAY_H

#include <cstddef>
#include <cstdint>
#include <string>

namespace game {
    class overlay {
    private:
        //// these fields cannot be changed
        std::string module;
        std::uint32_t load_address;
        ////

        [[nodiscard]] std::size_t offset_of(std::uint32_t address, std::size_t length) const;

    public:
        // runtime_error when the module is not the overlay of this name and address
        overlay(std::string module, const std::string& name, std::uint32_t load_address);

        // every reader throws runtime_error outside the module
        [[nodiscard]] int u8(std::uint32_t address) const;
        [[nodiscard]] int s16(std::uint32_t address) const;
        [[nodiscard]] std::uint32_t u32(std::uint32_t address) const;
    };
}

#endif //MHFU_ASS_DB_OVERLAY_H
