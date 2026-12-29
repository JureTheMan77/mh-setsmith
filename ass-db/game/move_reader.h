//
// The moves of the blade classes with their timing, read out of the instructions of the game.
//

#ifndef MHFU_ASS_DB_MOVE_READER_H
#define MHFU_ASS_DB_MOVE_READER_H

#include <map>
#include <string>
#include <vector>

#include "animation_reader.h"
#include "code_value.h"
#include "loaded_module.h"
#include "move.h"
#include "move_source.h"
#include "pose_reader.h"

namespace game {
    struct code_modules {
        const loaded_module& eboot;
        const loaded_module& task;
        const loaded_module& sub; // game_sub, loaded after task
    };

    // the animations every class shares
    constexpr int shared_animations = -1;

    // by weapon class
    using animation_packs = std::map<int, animation_lengths>;

    using pose_packs = std::map<int, hunter_poses>;

    // The hits of a class without poses have no top. runtime_error with the name of the move and the address when an instruction is not the expected one.
    [[nodiscard]] std::vector<move> read_moves(const code_modules& modules, const animation_packs& animations, const pose_packs& poses, const std::vector<move_source>& sources);

    [[nodiscard]] std::vector<code_value> read_code_values(const code_modules& modules, const std::vector<code_value_source>& sources);
    [[nodiscard]] std::vector<code_value> read_busy_frames(const code_modules& modules, const animation_packs& animations, const std::vector<busy_source>& sources);
}

#endif //MHFU_ASS_DB_MOVE_READER_H
