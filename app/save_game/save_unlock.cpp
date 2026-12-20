#include "save_unlock.h"

#include <cstdint>
#include <fstream>
#include <iterator>
#include <optional>
#include <tuple>

#include "aes128.h"
#include "psp_keys.h"
#include "save_error.h"
#include "sha1.h"

namespace {
    // the header, the two parts of the save the hunters are read from, the seed and the SHA1
    constexpr std::size_t shortest_save = 16 + 0xD6D60 + 0x6B100 + 4 + 20;
    constexpr std::size_t header = 16;
    constexpr std::size_t digest = 20;
    // the SHA1 covers the data without its last 12 bytes
    constexpr std::size_t unhashed_tail = 12;

    std::string through(const std::string& table, std::string bytes) {
        for (char& byte : bytes) {
            byte = table.at(static_cast<unsigned char>(byte));
        }
        return bytes;
    }

    std::uint32_t u32(const std::string& bytes, const std::size_t at) {
        std::uint32_t value = 0;
        for (std::size_t i = 0; i < 4; i++) {
            value |= static_cast<std::uint32_t>(static_cast<unsigned char>(bytes.at(at + i))) << (8 * i);
        }
        return value;
    }

    // the PSP layer: a key stream from the header and the key of the game
    std::string psp_layer(const std::string& file, const std::string& game_key) {
        std::string mixed = file.substr(0, header);
        for (std::size_t i = 0; i < header; i++) {
            mixed.at(i) = static_cast<char>(mixed.at(i) ^ save_game::psp_keys::key19DC.at(i) ^ game_key.at(i));
        }
        std::string seed = save_game::aes128_cbc_decrypt(save_game::psp_keys::kirk_header, mixed).substr(0, 12);
        for (std::size_t i = 0; i < seed.size(); i++) {
            seed.at(i) = static_cast<char>(seed.at(i) ^ save_game::psp_keys::key19CC.at(i));
        }
        const std::size_t length = file.size() - header;
        std::string blocks;
        blocks.reserve(length);
        for (std::uint32_t number = 1; number <= length / 16; number++) {
            blocks += seed;
            for (std::size_t i = 0; i < 4; i++) {
                blocks += static_cast<char>((number >> (8 * i)) & 0xFF);
            }
        }
        std::string body = save_game::aes128_cbc_decrypt(save_game::psp_keys::kirk_stream, blocks);
        for (std::size_t i = 0; i < length; i++) {
            body.at(i) = static_cast<char>(body.at(i) ^ file.at(header + i));
        }
        return body;
    }

    // the game layer: the seed in the last four bytes, words xored with two stepping keys, the SHA1 with the salt at the end
    std::optional<std::string> game_layer(const std::string& body, const user_data::save_cipher_data& cipher, const std::string& salt) {
        const std::string& table = cipher.get_decode_table();
        // game data of no FUComplete fits no save
        if (table.size() != 256 || cipher.get_modulus_low() == 0 || cipher.get_modulus_high() == 0) {
            return std::nullopt;
        }
        const std::uint32_t seed = u32(through(table, through(table, body.substr(body.size() - 4))), 0);
        std::uint32_t low = (seed & 0xFFFF) != 0 ? seed & 0xFFFF : static_cast<std::uint32_t>(cipher.get_seed_default_low());
        std::uint32_t high = (seed >> 16) != 0 ? seed >> 16 : static_cast<std::uint32_t>(cipher.get_seed_default_high());
        std::string plain = through(table, body.substr(0, body.size() - 4));
        for (std::size_t at = 0; at + 4 <= plain.size(); at += 4) {
            low = low * static_cast<std::uint32_t>(cipher.get_multiplier_low()) % static_cast<std::uint32_t>(cipher.get_modulus_low());
            high = high * static_cast<std::uint32_t>(cipher.get_multiplier_high()) % static_cast<std::uint32_t>(cipher.get_modulus_high());
            const std::uint32_t key = (high << 16) + low;
            for (std::size_t i = 0; i < 4; i++) {
                plain.at(at + i) = static_cast<char>(plain.at(at + i) ^ static_cast<char>((key >> (8 * i)) & 0xFF));
            }
        }
        plain = through(table, plain);
        std::string data = plain.substr(0, plain.size() - digest);
        if (save_game::sha1(data.substr(0, data.size() - unhashed_tail) + salt) != plain.substr(plain.size() - digest)) {
            return std::nullopt;
        }
        return data;
    }
}

std::string save_game::read_file(const std::filesystem::path& path) {
    std::error_code error;
    if (!std::filesystem::is_regular_file(path, error)) {
        throw save_error(save_error::reason::unreadable);
    }
    // a save is 1.5 MB, a larger file is not read whole
    constexpr std::uintmax_t largest_save = 4 * 1024 * 1024;
    const std::uintmax_t size = std::filesystem::file_size(path, error);
    if (error) {
        throw save_error(save_error::reason::unreadable);
    }
    if (size > largest_save) {
        throw save_error(save_error::reason::not_a_save);
    }
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        throw save_error(save_error::reason::unreadable);
    }
    std::string bytes{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    if (in.bad()) {
        throw save_error(save_error::reason::unreadable);
    }
    return bytes;
}

save_game::unlocked_save save_game::unlock(const std::string& file, const user_data::save_cipher_data& cipher) {
    if (file.size() < shortest_save || file.size() % 16 != 0) {
        throw save_error(save_error::reason::not_a_save);
    }
    // FUComplete saves with the western keys, the plain Japanese game with its own
    for (const auto& [from, key, salt] : {std::tuple{region::western, cipher.get_western_key(), cipher.get_western_salt()},
                                          std::tuple{region::japan, cipher.get_japan_key(), cipher.get_japan_salt()}}) {
        if (key.size() != 16) {
            continue;
        }
        if (std::optional<std::string> data = game_layer(psp_layer(file, key), cipher, salt)) {
            return {from, std::move(*data)};
        }
    }
    throw save_error(save_error::reason::damaged);
}
