//
// A small game written as the importer writes the real one, for the tests without the ISO: five Attack pieces reach
// Attack Up (Small) only together, five Guts pieces reach Guts, no piece has a slot.
//

#ifndef MHFU_TEST_SUPPORT_MADE_UP_GAME_H
#define MHFU_TEST_SUPPORT_MADE_UP_GAME_H

#include <filesystem>

namespace test_support {
    void write_made_up_game(const std::filesystem::path& file);
}

#endif //MHFU_TEST_SUPPORT_MADE_UP_GAME_H
