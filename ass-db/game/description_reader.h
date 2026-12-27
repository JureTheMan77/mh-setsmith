//
// What the game says of its items and gear.
//

#ifndef MHFU_ASS_DB_DESCRIPTION_READER_H
#define MHFU_ASS_DB_DESCRIPTION_READER_H

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "loaded_module.h"

namespace game {
    // one line without the colours, empty where the game has only a filler
    [[nodiscard]] std::string plain_description(const std::string& text);

    // of gear, by its index: several pieces share a text, the table says which
    [[nodiscard]] std::vector<std::string> gear_descriptions(const loaded_module& eboot, std::uint32_t table, const std::vector<std::string>& texts, std::size_t count);
}

#endif //MHFU_ASS_DB_DESCRIPTION_READER_H
