//
// The modules the game has in memory at once, read by one address.
//

#ifndef MHFU_ASS_DB_PROGRAM_MEMORY_H
#define MHFU_ASS_DB_PROGRAM_MEMORY_H

#include <cstdint>
#include <vector>

#include "loaded_module.h"

namespace game {
    class program_memory {
    public:
        // the modules have to outlive it
        explicit program_memory(std::vector<const loaded_module*> modules);

        [[nodiscard]] bool holds(std::uint32_t address) const;

        // every reader throws runtime_error outside the modules
        [[nodiscard]] int u8(std::uint32_t address) const;
        [[nodiscard]] int u16(std::uint32_t address) const;
        [[nodiscard]] std::uint32_t u32(std::uint32_t address) const;
        [[nodiscard]] float f32(std::uint32_t address) const;

    private:
        [[nodiscard]] const loaded_module& at(std::uint32_t address) const;

        std::vector<const loaded_module*> modules;
    };
}

#endif //MHFU_ASS_DB_PROGRAM_MEMORY_H
