#include "made_up_save.h"

#include <array>
#include <map>
#include <optional>
#include <stdexcept>
#include <utility>

#include "data_structures/armor_piece_record.h"
#include "data_structures/decoration.h"
#include "data_structures/weapon.h"
#include "save_game/aes128.h"
#include "save_game/sha1.h"

namespace {
    // the offsets save_game::hunters_of reads, written out again so a wrong offset there fails the round trip
    constexpr std::array<std::size_t, 3> block_offsets = {0xB60, 0x6BC60, 0xD6D60};
    constexpr std::size_t block_size = 0x6B100;
    constexpr std::size_t name_at = 0x4A0;
    constexpr std::size_t name_units = 8;
    constexpr std::size_t sex_at = 0x4B3;
    constexpr std::size_t level_at = 0x4B8;
    constexpr std::size_t obtained_bits = 0x6AC54;
    constexpr std::size_t item_box_at = 0x3428;
    constexpr std::size_t pouch_at = 0x43C8;
    constexpr std::size_t pouch_entries = 24;
    constexpr std::size_t equipment_at = 0x548;
    constexpr std::size_t equipment_entry = 12;
    constexpr std::size_t money_at = 0x696F0;
    // without the page items the boxes hold 800 entries
    constexpr std::size_t box_entries = 800;
    // the header, the seed and the SHA1 around the data
    constexpr std::size_t header_size = 16;
    constexpr std::size_t seed_size = 4;
    constexpr std::size_t digest_size = 20;
    constexpr std::size_t unhashed_tail = 12;

    std::string from_hex(const std::string& hex) {
        std::string out;
        for (std::size_t i = 0; i < hex.size(); i += 2) {
            out.push_back(static_cast<char>(std::stoi(hex.substr(i, 2), nullptr, 16)));
        }
        return out;
    }

    // the fixed keys of the PSP, typed here again so the tests do not take them from the code they check
    const std::string key19CC = from_hex("7044a3aeef5da5f2857ff2d694f5363b");
    const std::string key19DC = from_hex("ec6d29592635a57f972a0dbca3263300");
    const std::string kirk_header = from_hex("5dc71139d01938bc027fdddcb0837d9d");
    const std::string kirk_stream = from_hex("03b302e85ff381b13b8daa2a90ff5e61");

    std::string through(const std::string& map, std::string bytes) {
        for (char& byte : bytes) {
            byte = map.at(static_cast<unsigned char>(byte));
        }
        return bytes;
    }

    void put_u16(std::string& data, const std::size_t at, const unsigned value) {
        data.at(at) = static_cast<char>(value & 0xFF);
        data.at(at + 1) = static_cast<char>((value >> 8) & 0xFF);
    }

    // UTF-8 to UTF-16 code units, characters outside the basic plane are not needed
    std::vector<unsigned> utf16_of(const std::string& name) {
        std::vector<unsigned> units;
        for (std::size_t i = 0; i < name.size();) {
            const auto byte = static_cast<unsigned char>(name.at(i));
            if (byte < 0x80) {
                units.push_back(byte);
                i += 1;
            }
            else if ((byte & 0xE0) == 0xC0) {
                units.push_back((byte & 0x1Fu) << 6 | (static_cast<unsigned char>(name.at(i + 1)) & 0x3Fu));
                i += 2;
            }
            else if ((byte & 0xF0) == 0xE0) {
                units.push_back((byte & 0x0Fu) << 12 | (static_cast<unsigned char>(name.at(i + 1)) & 0x3Fu) << 6 | (static_cast<unsigned char>(name.at(i + 2)) & 0x3Fu));
                i += 3;
            }
            else {
                throw std::invalid_argument("a made up name takes characters of the basic plane only");
            }
        }
        if (units.size() > name_units) {
            throw std::invalid_argument("a made up name has at most eight characters");
        }
        return units;
    }

    void put_items(std::string& data, const std::size_t at, const std::size_t entries, const std::vector<std::pair<int, int>>& items) {
        if (items.size() > entries) {
            throw std::invalid_argument("more made up items than the box holds");
        }
        for (std::size_t entry = 0; entry < items.size(); entry++) {
            put_u16(data, at + 4 * entry, static_cast<unsigned>(items.at(entry).first));
            put_u16(data, at + 4 * entry + 2, static_cast<unsigned>(items.at(entry).second));
        }
    }

    void put_hunter(std::string& data, const save_game::hunter_block& hunter) {
        const std::size_t block = block_offsets.at(static_cast<std::size_t>(hunter.get_slot()));
        const std::vector<unsigned> name = utf16_of(hunter.get_name());
        for (std::size_t unit = 0; unit < name.size(); unit++) {
            put_u16(data, block + name_at + 2 * unit, name.at(unit));
        }
        data.at(block + sex_at) = hunter.get_sex() == search_logic::hunter_sex::male ? 0 : 1;
        put_u16(data, block + level_at, static_cast<unsigned>(hunter.get_level()));
        for (const int item : hunter.get_obtained()) {
            char& bits = data.at(block + obtained_bits + static_cast<std::size_t>(item) / 8);
            bits = static_cast<char>(bits | 1 << item % 8);
        }
        put_u16(data, block + money_at, static_cast<unsigned>(hunter.get_money()) & 0xFFFF);
        put_u16(data, block + money_at + 2, static_cast<unsigned>(hunter.get_money()) >> 16);
        put_items(data, block + item_box_at, box_entries, hunter.get_item_box());
        put_items(data, block + pouch_at, pouch_entries, hunter.get_pouch());
        const std::vector<save_game::box_entry>& equipment = hunter.get_equipment();
        if (equipment.size() > box_entries) {
            throw std::invalid_argument("more made up equipment than the box holds");
        }
        for (std::size_t entry = 0; entry < equipment.size(); entry++) {
            const save_game::box_entry& piece = equipment.at(entry);
            const std::size_t at = block + equipment_at + equipment_entry * entry;
            data.at(at) = 1;
            data.at(at + 1) = static_cast<char>(piece.get_kind());
            put_u16(data, at + 2, static_cast<unsigned>(piece.get_id()));
            put_u16(data, at + 4, static_cast<unsigned>(piece.get_field4()));
            if (piece.get_decorations().size() > 3) {
                throw std::invalid_argument("a made up piece has at most three decorations");
            }
            for (std::size_t slot = 0; slot < piece.get_decorations().size(); slot++) {
                put_u16(data, at + 6 + 2 * slot, static_cast<unsigned>(piece.get_decorations().at(slot)));
            }
        }
    }

    // the first item from 1 up whose name the predicate takes
    int first_item(const user_data::loaded_game& game, const auto& takes) {
        for (int item = 1; item < 0x10000; item++) {
            if (const std::optional<std::string> name = game.item_name(item); name && takes(*name)) {
                return item;
            }
        }
        throw std::runtime_error("the game data has no such item");
    }
}

std::string save_game_test::lock_save(const std::string& plain_body, const user_data::save_cipher_data& cipher, const bool japan, const std::uint32_t seed) {
    const std::string& table = cipher.get_decode_table();
    std::string untable(256, '\0');
    for (std::size_t i = 0; i < 256; i++) {
        untable.at(static_cast<unsigned char>(table.at(i))) = static_cast<char>(i);
    }
    const std::string& key = japan ? cipher.get_japan_key() : cipher.get_western_key();
    const std::string& salt = japan ? cipher.get_japan_salt() : cipher.get_western_salt();

    // the game layer, the other way round
    const std::string plain = plain_body + save_game::sha1(plain_body.substr(0, plain_body.size() - unhashed_tail) + salt);
    std::string body = through(untable, plain);
    std::uint32_t low = (seed & 0xFFFF) != 0 ? seed & 0xFFFF : static_cast<std::uint32_t>(cipher.get_seed_default_low());
    std::uint32_t high = (seed >> 16) != 0 ? seed >> 16 : static_cast<std::uint32_t>(cipher.get_seed_default_high());
    for (std::size_t at = 0; at + 4 <= body.size(); at += 4) {
        low = low * static_cast<std::uint32_t>(cipher.get_multiplier_low()) % static_cast<std::uint32_t>(cipher.get_modulus_low());
        high = high * static_cast<std::uint32_t>(cipher.get_multiplier_high()) % static_cast<std::uint32_t>(cipher.get_modulus_high());
        const std::uint32_t stream_key = (high << 16) + low;
        for (std::size_t i = 0; i < 4; i++) {
            body.at(at + i) = static_cast<char>(body.at(at + i) ^ static_cast<char>((stream_key >> (8 * i)) & 0xFF));
        }
    }
    body = through(untable, body);
    std::string seed_bytes;
    for (std::size_t i = 0; i < seed_size; i++) {
        seed_bytes += static_cast<char>((seed >> (8 * i)) & 0xFF);
    }
    body += through(untable, through(untable, seed_bytes));
    if (body.size() % 16 != 0) {
        throw std::invalid_argument("the body of a save is a whole number of AES blocks");
    }

    // the PSP layer: the stream is the same both ways
    std::string header;
    for (std::size_t i = 0; i < header_size; i++) {
        header += static_cast<char>(0x30 + i * 7);
    }
    std::string mixed = header;
    for (std::size_t i = 0; i < header_size; i++) {
        mixed.at(i) = static_cast<char>(mixed.at(i) ^ key19DC.at(i) ^ key.at(i));
    }
    std::string seed_block = save_game::aes128_cbc_decrypt(kirk_header, mixed).substr(0, 12);
    for (std::size_t i = 0; i < seed_block.size(); i++) {
        seed_block.at(i) = static_cast<char>(seed_block.at(i) ^ key19CC.at(i));
    }
    std::string blocks;
    for (std::uint32_t number = 1; number <= body.size() / 16; number++) {
        blocks += seed_block;
        for (std::size_t i = 0; i < 4; i++) {
            blocks += static_cast<char>((number >> (8 * i)) & 0xFF);
        }
    }
    const std::string stream = save_game::aes128_cbc_decrypt(kirk_stream, blocks);
    for (std::size_t i = 0; i < body.size(); i++) {
        body.at(i) = static_cast<char>(body.at(i) ^ stream.at(i));
    }
    return header + body;
}

std::string save_game_test::made_up_save(const std::vector<save_game::hunter_block>& hunters, const user_data::save_cipher_data& cipher) {
    // the data of the shortest file save_game::unlock takes: header and body whole AES blocks, the body ends with the SHA1 and the seed
    std::size_t file_size = header_size + block_offsets.back() + block_size + digest_size + seed_size;
    file_size = (file_size + 15) / 16 * 16;
    std::string data(file_size - header_size - digest_size - seed_size, '\0');
    for (const save_game::hunter_block& hunter : hunters) {
        put_hunter(data, hunter);
    }
    return lock_save(data, cipher, false, 0x2468ACE1);
}

std::vector<save_game::hunter_block> save_game_test::sample_hunters(const user_data::loaded_game& game) {
    constexpr int leggings_kind = 0;
    constexpr int leggings_type = 5;
    constexpr int blade_kind = 5;
    constexpr int ranged_kind = 6;
    // stage 1 with the barrel
    constexpr int stage_one_barrel = 0x21;

    std::map<std::string, int> decoration_names;
    for (const auto& [id, decoration] : game.get_decoration_lookup()) {
        decoration_names.emplace(decoration.get_name(), id);
    }
    const int decoration = first_item(game, [&](const std::string& name) { return decoration_names.contains(name); });
    if (game.get_materials().empty()) {
        throw std::runtime_error("the game data has no materials");
    }
    const int material = game.get_materials().front().get_item_id();

    // the first piece of each type the save can hold that the male second hunter wears, the decoration on the first of them
    std::map<int, int> first_pieces; // type -> game index
    for (const data_structures::armor_piece_record& record : game.get_data().get_armor_pieces()) {
        if (!record.is_male()) {
            continue;
        }
        const int type = std::to_underlying(record.get_piece()->get_type()) + 1;
        if (const std::optional<int> index = game.piece_game_index(record.get_piece()->get_id())) {
            first_pieces.try_emplace(type, *index);
        }
    }
    std::vector<save_game::box_entry> armor;
    for (const auto& [type, index] : first_pieces) {
        armor.emplace_back(type == leggings_type ? leggings_kind : type, index + 1, 0, armor.empty() ? std::vector<int>{decoration} : std::vector<int>{});
    }

    // the first weapon of each class the save can hold
    std::map<data_structures::weapon_class, const data_structures::weapon*> first_weapons;
    for (const data_structures::weapon& weapon : game.get_weapons().get_weapons()) {
        if (game.weapon_game_index(weapon.get_id())) {
            first_weapons.try_emplace(weapon.get_class(), &weapon);
        }
    }
    std::vector<save_game::box_entry> weapons;
    for (const auto& [kind, weapon] : first_weapons) {
        const int field4 = kind == data_structures::weapon_class::light_bowgun ? stage_one_barrel : 0;
        weapons.emplace_back(weapon->is_ranged() ? ranged_kind : blade_kind, *game.weapon_game_index(weapon->get_id()), field4, std::vector<int>{});
    }

    std::vector<save_game::box_entry> equipment = std::move(armor);
    equipment.insert(equipment.end(), weapons.begin(), weapons.end());
    return {
        // a capital Z with caron, two bytes in UTF-8
        {0, "\xC5\xBD" "ana", 4834, {}, {{material, 4}}, {}, search_logic::hunter_sex::female, {material}, 2},
        {1, "Hunter", 242842, {{material, 5}, {decoration, 2}}, {{material, 3}}, std::move(equipment), search_logic::hunter_sex::male, {material, decoration}, 4},
        {2, "", 0, {}, {}, {}, search_logic::hunter_sex::male, {}, 0},
    };
}
