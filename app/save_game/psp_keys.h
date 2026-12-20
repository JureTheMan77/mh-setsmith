//
// The four fixed keys of the PSP save layer. They are in no file of the game but in the PSP itself, the
// values are those of PPSSPP: key19CC and key19DC in Core/HLE/sceChnnlsv.cpp, keyvault[0x12] and
// keyvault[0x64] in ext/libkirk/kirk_engine.c.
//

#ifndef MHFU_APP_PSP_KEYS_H
#define MHFU_APP_PSP_KEYS_H

#include <string_view>

namespace save_game::psp_keys {
    // the first 12 bytes go over the unlocked header
    constexpr std::string_view key19CC{"\x70\x44\xA3\xAE\xEF\x5D\xA5\xF2\x85\x7F\xF2\xD6\x94\xF5\x36\x3B", 16};
    // goes over the header with the key of the game before unlocking
    constexpr std::string_view key19DC{"\xEC\x6D\x29\x59\x26\x35\xA5\x7F\x97\x2A\x0D\xBC\xA3\x26\x33\x00", 16};
    // AES key of the header
    constexpr std::string_view kirk_header{"\x5D\xC7\x11\x39\xD0\x19\x38\xBC\x02\x7F\xDD\xDC\xB0\x83\x7D\x9D", 16};
    // AES key of the key stream
    constexpr std::string_view kirk_stream{"\x03\xB3\x02\xE8\x5F\xF3\x81\xB1\x3B\x8D\xAA\x2A\x90\xFF\x5E\x61", 16};
}

#endif //MHFU_APP_PSP_KEYS_H
