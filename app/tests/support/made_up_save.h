//
// A save of three made up hunters, locked the other way round than save_game::unlock unlocks it, so the tests need no save of the developer.
//

#ifndef MHFU_TEST_SUPPORT_MADE_UP_SAVE_H
#define MHFU_TEST_SUPPORT_MADE_UP_SAVE_H

#include <cstdint>
#include <string>
#include <vector>

#include "save_game/hunter_block.h"
#include "search_session/loaded_game.h"
#include "search_session/save_cipher_data.h"

namespace save_game_test {
    // the file of a save holding plain_body, with the keys and salt of one region and the seed in its last four bytes
    [[nodiscard]] std::string lock_save(const std::string& plain_body, const user_data::save_cipher_data& cipher, bool japan, std::uint32_t seed);

    // the shortest save with the hunters at their slots, locked with the western keys; names of at most eight UTF-16 units
    [[nodiscard]] std::string made_up_save(const std::vector<save_game::hunter_block>& hunters, const user_data::save_cipher_data& cipher);

    // three hunters: the first female with a material and 4834z, the second male with the first piece of each type he wears, the first decoration, the first weapon of each class,
    // a material and 242842z, the third without a name and empty
    [[nodiscard]] std::vector<save_game::hunter_block> sample_hunters(const user_data::loaded_game& game);
}

#endif //MHFU_TEST_SUPPORT_MADE_UP_SAVE_H
