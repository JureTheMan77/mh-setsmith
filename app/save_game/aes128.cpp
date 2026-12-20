#include "aes128.h"

#include <stdexcept>

namespace {
    std::uint8_t times(std::uint8_t a, std::uint8_t b) {
        std::uint8_t product = 0;
        while (b != 0) {
            if ((b & 1) != 0) {
                product ^= a;
            }
            a = static_cast<std::uint8_t>((a << 1) ^ ((a & 0x80) != 0 ? 0x1B : 0));
            b >>= 1;
        }
        return product;
    }

    struct boxes {
        std::array<std::uint8_t, 256> forward{};
        std::array<std::uint8_t, 256> inverse{};
    };

    // the S-box from the inverse in GF(2^8) and the affine map of FIPS-197 5.1.1
    boxes make_boxes() {
        boxes out;
        for (int x = 0; x < 256; x++) {
            std::uint8_t inverse = 0;
            for (int y = 1; y < 256 && x != 0; y++) {
                if (times(static_cast<std::uint8_t>(x), static_cast<std::uint8_t>(y)) == 1) {
                    inverse = static_cast<std::uint8_t>(y);
                    break;
                }
            }
            std::uint8_t s = inverse;
            for (int shift = 1; shift <= 4; shift++) {
                s ^= static_cast<std::uint8_t>((inverse << shift) | (inverse >> (8 - shift)));
            }
            s ^= 0x63;
            out.forward.at(x) = s;
            out.inverse.at(s) = static_cast<std::uint8_t>(x);
        }
        return out;
    }

    const boxes& sbox() {
        static const boxes made = make_boxes();
        return made;
    }
}

save_game::aes128::aes128(const std::string_view key) {
    if (key.size() != 16) {
        throw std::invalid_argument("An AES-128 key has 16 bytes");
    }
    for (size_t i = 0; i < 16; i++) {
        round_keys.at(i) = static_cast<std::uint8_t>(key.at(i));
    }
    std::uint8_t rcon = 1;
    for (size_t i = 16; i < round_keys.size(); i += 4) {
        std::array<std::uint8_t, 4> word{round_keys.at(i - 4), round_keys.at(i - 3), round_keys.at(i - 2), round_keys.at(i - 1)};
        if (i % 16 == 0) {
            word = {static_cast<std::uint8_t>(sbox().forward.at(word[1]) ^ rcon), sbox().forward.at(word[2]), sbox().forward.at(word[3]), sbox().forward.at(word[0])};
            rcon = times(rcon, 2);
        }
        for (size_t j = 0; j < 4; j++) {
            round_keys.at(i + j) = static_cast<std::uint8_t>(round_keys.at(i - 16 + j) ^ word.at(j));
        }
    }
}

std::string save_game::aes128::decrypt_block(const std::string_view block) const {
    if (block.size() != 16) {
        throw std::invalid_argument("An AES block has 16 bytes");
    }
    std::array<std::uint8_t, 16> state{};
    for (size_t i = 0; i < 16; i++) {
        state.at(i) = static_cast<std::uint8_t>(static_cast<std::uint8_t>(block.at(i)) ^ round_keys.at(160 + i));
    }
    for (int round = 9; round >= 0; round--) {
        // InvShiftRows: row r of the column-major state turns right by r
        std::array<std::uint8_t, 16> shifted{};
        for (size_t column = 0; column < 4; column++) {
            for (size_t row = 0; row < 4; row++) {
                shifted.at(((column + row) % 4) * 4 + row) = state.at(column * 4 + row);
            }
        }
        for (size_t i = 0; i < 16; i++) {
            state.at(i) = static_cast<std::uint8_t>(sbox().inverse.at(shifted.at(i)) ^ round_keys.at(static_cast<size_t>(round) * 16 + i));
        }
        if (round == 0) {
            break;
        }
        for (size_t column = 0; column < 4; column++) {
            const std::uint8_t a = state.at(column * 4);
            const std::uint8_t b = state.at(column * 4 + 1);
            const std::uint8_t c = state.at(column * 4 + 2);
            const std::uint8_t d = state.at(column * 4 + 3);
            state.at(column * 4) = times(a, 0x0e) ^ times(b, 0x0b) ^ times(c, 0x0d) ^ times(d, 0x09);
            state.at(column * 4 + 1) = times(a, 0x09) ^ times(b, 0x0e) ^ times(c, 0x0b) ^ times(d, 0x0d);
            state.at(column * 4 + 2) = times(a, 0x0d) ^ times(b, 0x09) ^ times(c, 0x0e) ^ times(d, 0x0b);
            state.at(column * 4 + 3) = times(a, 0x0b) ^ times(b, 0x0d) ^ times(c, 0x09) ^ times(d, 0x0e);
        }
    }
    return {state.begin(), state.end()};
}

std::string save_game::aes128_cbc_decrypt(const std::string_view key, const std::string_view data) {
    if (data.size() % 16 != 0) {
        throw std::invalid_argument("AES-CBC data has a multiple of 16 bytes");
    }
    const aes128 cipher(key);
    std::string out(data.size(), '\0');
    for (size_t at = 0; at < data.size(); at += 16) {
        const std::string plain = cipher.decrypt_block(data.substr(at, 16));
        for (size_t i = 0; i < 16; i++) {
            const char previous = at == 0 ? '\0' : data.at(at - 16 + i);
            out.at(at + i) = static_cast<char>(plain.at(i) ^ previous);
        }
    }
    return out;
}
