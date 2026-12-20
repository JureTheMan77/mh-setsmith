//
// What unlocking a save of the game needs, read from the game's code: the EBOOT for the Japanese keys and the
// inner cipher, FUComplete's /FUC/PRELOAD.BIN for the western ones.
// The values never go into the repository.
//

#ifndef MHFU_ASS_DB_SAVE_KEYS_H
#define MHFU_ASS_DB_SAVE_KEYS_H

#include <string>

namespace game {
    struct region_keys {
        std::string psp_key; // 16 bytes
        std::string salt; // 20 bytes
    };

    struct save_cipher {
        std::string decode_table; // 256 bytes, a permutation
        int seed_default_low = 0;
        int seed_default_high = 0;
        int multiplier_low = 0;
        int modulus_low = 0;
        int multiplier_high = 0;
        int modulus_high = 0;
        region_keys japan;
        region_keys western;
    };

    // runtime_error when the code is not the one the addresses were found in
    save_cipher read_save_cipher(const std::string& eboot, const std::string& preload);
}

#endif //MHFU_ASS_DB_SAVE_KEYS_H
