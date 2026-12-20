//
// SHA-1 (FIPS 180-4), which the game uses to check its own layer of the save.
//

#ifndef MHFU_APP_SHA1_H
#define MHFU_APP_SHA1_H

#include <string>
#include <string_view>

namespace save_game {
    // the 20 raw bytes of the digest
    [[nodiscard]] std::string sha1(std::string_view data);
} // save_game

#endif //MHFU_APP_SHA1_H
