//
// AES-128 decryption (FIPS-197), the only direction reading a save game needs.
//

#ifndef MHFU_APP_AES128_H
#define MHFU_APP_AES128_H

#include <array>
#include <cstdint>
#include <string>
#include <string_view>

namespace save_game {
    class aes128 {
    private:
        //// these fields cannot be changed
        // eleven round keys of 16 bytes
        std::array<std::uint8_t, 176> round_keys{};
        ////

    public:
        // 16 bytes, invalid_argument otherwise
        explicit aes128(std::string_view key);

        // 16 bytes in, 16 bytes out, invalid_argument otherwise
        [[nodiscard]] std::string decrypt_block(std::string_view block) const;
    };

    // CBC with an IV of zeros, the length a multiple of 16, invalid_argument otherwise
    [[nodiscard]] std::string aes128_cbc_decrypt(std::string_view key, std::string_view data);
} // save_game

#endif //MHFU_APP_AES128_H
