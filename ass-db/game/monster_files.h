//
// The files of DATA.BIN that belong to one kind of monster.
//

#ifndef MHFU_ASS_DB_MONSTER_FILES_H
#define MHFU_ASS_DB_MONSTER_FILES_H

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "loaded_module.h"

namespace game {
    // a file of DATA.BIN by its number
    using subfile_reader = std::function<std::string(std::size_t)>;

    struct monster_files {
        std::optional<loaded_module> overlay; // many kinds have their code there, the others in task
        std::string model; // with its skeleton and animations
    };

    [[nodiscard]] monster_files read_monster_files(const subfile_reader& files, int kind);

    // only its code, nothing for a kind that has it in task
    [[nodiscard]] std::optional<loaded_module> read_monster_overlay(const subfile_reader& files, int kind);

    // the first of the kinds that fight alike
    [[nodiscard]] int family_of(const loaded_module& eboot, int kind);

    // a record of the list of spheres a kind is hit in
    struct sphere_record {
        std::uint32_t address;
        int part; // of the resistances
        int counted; // the part whose health it wears down
    };

    // The records in the order the game tries them, only the ones a shot can hit. They lie in task or in the overlay of the kind.
    [[nodiscard]] std::vector<sphere_record> read_sphere_records(const loaded_module& task, const monster_files& files, int kind);

    // the module that holds the records
    [[nodiscard]] const loaded_module& sphere_module(const loaded_module& task, const monster_files& files);
}

#endif //MHFU_ASS_DB_MONSTER_FILES_H
