//
// The program that a monster follows on a map: groups of scripts, each a row of commands. It is only read here, nothing runs.
//

#ifndef MHFU_ASS_DB_MONSTER_PROGRAM_H
#define MHFU_ASS_DB_MONSTER_PROGRAM_H

#include <compare>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "program_memory.h"

namespace game {
    struct script_name {
        std::size_t group;
        std::size_t number;

        auto operator<=>(const script_name&) const = default;
    };

    // the code of a command and the bytes after it
    using program_command = std::vector<int>;

    class monster_program {
    public:
        // the address is that of the list of groups
        monster_program(program_memory memory, std::uint32_t address);

        // empty when the program has no such script, otherwise it ends with a command 0
        [[nodiscard]] std::vector<program_command> script(const script_name& name) const;

        // whether the monster may come to a command with this code
        [[nodiscard]] bool uses(int code) const;

    private:
        program_memory memory;
        std::vector<std::uint32_t> groups; // 0 for one it does not have
    };

    constexpr std::size_t first_group = 0; // what the game begins with
    constexpr std::size_t most_first_scripts = 64;

    // the script that the command calls
    [[nodiscard]] std::optional<script_name> called_by(const program_command& command);
}

#endif //MHFU_ASS_DB_MONSTER_PROGRAM_H
