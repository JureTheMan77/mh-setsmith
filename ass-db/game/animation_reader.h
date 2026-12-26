//
// The lengths of the hunter's animations, from the packs in DATA.BIN.
//

#ifndef MHFU_ASS_DB_ANIMATION_READER_H
#define MHFU_ASS_DB_ANIMATION_READER_H

#include <map>
#include <string>

namespace game {
    // units by number, two units pass in a frame
    using animation_lengths = std::map<int, int>;

    // first is the number of the first animation of the pack, runtime_error when the pack is broken
    [[nodiscard]] animation_lengths read_animation_lengths(const std::string& pack, int first);
}

#endif //MHFU_ASS_DB_ANIMATION_READER_H
