//
// How far a hunter is, as the villagers, the shops and the farm ask for it.
//

#ifndef MHFU_ASS_DB_PROGRESS_READER_H
#define MHFU_ASS_DB_PROGRESS_READER_H

#include <cstdint>

#include "loaded_module.h"
#include "unlock.h"

namespace game {
    // the number an instruction puts in a register, runtime_error for any other instruction
    [[nodiscard]] int constant_at(const loaded_module& module, std::uint32_t address);

    class progress_reader {
    private:
        const loaded_module& eboot;
        const loaded_module& sub;

        // a list of quests that ends with 0
        void add_list(std::uint32_t table, int stars, unlock& out) const;

    public:
        progress_reader(const loaded_module& eboot, const loaded_module& sub) : eboot(eboot), sub(sub) {}

        // the goals 0x09C14800 checks, invalid_argument for one that is not a finished quest
        [[nodiscard]] unlock after_goal(int goal) const;

        // the stages 2 to 14 of 0x09C14300
        [[nodiscard]] unlock after_stage(int stage) const;

        // every quest of the guild with so many stars, 9 to 11 are G1 to G3
        [[nodiscard]] unlock after_all_of_guild(int least_stars, int most_stars) const;
    };
}

#endif //MHFU_ASS_DB_PROGRESS_READER_H
