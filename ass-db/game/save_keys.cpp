#include "save_keys.h"

#include <array>
#include <cstdint>
#include <format>
#include <optional>
#include <set>
#include <stdexcept>

#include "../iso/iso_error.h"
#include "../util/bytes.h"

namespace {
    // the EBOOT has one segment, address 0x08804000 at file offset 0x25B4
    constexpr std::uint32_t eboot_base = 0x08801A4C;
    // PRELOAD.BIN is loaded at PreloaderExec - 4
    constexpr std::uint32_t preload_base = 0x089C752C;

    // the Japanese key is the low byte of 16 addiu from zero, the same code a second time further on
    constexpr std::uint32_t japan_key_code = 0x088C2384;
    constexpr std::uint32_t japan_key_copy = 0x088C40A4;
    constexpr std::array<std::uint32_t, 16> japan_key_offsets = {0, 0x20, 0x2C, 0x34, 0x3C, 0x44, 0x4C, 0x54, 0x5C, 0x64, 0x6C, 0x74, 0x7C, 0x84, 0x8C, 0x94};
    constexpr std::uint32_t japan_salt = 0x089AFF98;
    constexpr std::uint32_t decode_table = 0x089AFD58;

    // FUComplete copies its keys over the Japanese ones, which it addresses through the 0x4... mirror
    constexpr std::uint32_t key_target = 0x488C2384;
    constexpr std::uint32_t salt_target = 0x489AFF98;

    constexpr std::uint32_t seed_default_low = 0x088C58AC;
    constexpr std::uint32_t seed_default_high = 0x088C58C0;
    constexpr std::uint32_t multiplier_low = 0x088C58D4;
    constexpr std::uint32_t modulus_low = 0x088C58D8;
    constexpr std::uint32_t multiplier_high = 0x088C58E8;
    constexpr std::uint32_t modulus_high = 0x088C58EC;

    constexpr std::uint32_t opcode_addiu = 0x09;
    constexpr std::uint32_t opcode_ori = 0x0D;
    constexpr std::uint32_t opcode_lui = 0x0F;
    constexpr std::uint32_t a0 = 4;
    constexpr std::uint32_t a1 = 5;

    std::string slice(const std::string& file, const char* name, const size_t offset, const size_t length) {
        if (!bytes::fits(file, offset, length)) {
            throw std::runtime_error(std::string(name) + " is too short for the save keys");
        }
        return file.substr(offset, length);
    }

    std::uint32_t word_at(const std::string& file, const char* name, const size_t offset) {
        return bytes::u32(slice(file, name, offset, 4), 0);
    }

    std::uint32_t eboot_word(const std::string& eboot, const std::uint32_t address) {
        return word_at(eboot, "EBOOT.BIN", address - eboot_base);
    }

    std::uint32_t opcode(const std::uint32_t word) { return word >> 26; }
    std::uint32_t rs(const std::uint32_t word) { return (word >> 21) & 31; }
    std::uint32_t rt(const std::uint32_t word) { return (word >> 16) & 31; }
    std::uint32_t immediate(const std::uint32_t word) { return word & 0xFFFF; }

    // the value of addiu or ori from zero, as the game loads its constants
    int constant(const std::string& eboot, const std::uint32_t address) {
        const std::uint32_t word = eboot_word(eboot, address);
        const bool addiu = opcode(word) == opcode_addiu && immediate(word) < 0x8000;
        if ((!addiu && opcode(word) != opcode_ori) || rs(word) != 0) {
            throw std::runtime_error(std::format("EBOOT.BIN has no constant of the save cipher at {}", address));
        }
        return static_cast<int>(immediate(word));
    }

    std::string japan_key(const std::string& eboot, const std::uint32_t code) {
        std::string key;
        for (const std::uint32_t offset : japan_key_offsets) {
            const std::uint32_t word = eboot_word(eboot, code + offset);
            if (opcode(word) != opcode_addiu || rs(word) != 0 || (rt(word) != 2 && rt(word) != 3)) {
                throw std::runtime_error(std::format("EBOOT.BIN does not build the Japanese save key at {}", code + offset));
            }
            key += static_cast<char>(word & 0xFF);
        }
        return key;
    }

    // the address lui rt and addiu rt, rt at offset make, none when the two words are not that
    std::optional<std::uint32_t> address_made(const std::string& preload, const size_t offset, const std::uint32_t reg) {
        if (!bytes::fits(preload, offset, 8)) {
            return std::nullopt;
        }
        const std::uint32_t upper = bytes::u32(preload, offset);
        const std::uint32_t lower = bytes::u32(preload, offset + 4);
        if (opcode(upper) != opcode_lui || rt(upper) != reg || opcode(lower) != opcode_addiu || rs(lower) != reg || rt(lower) != reg) {
            return std::nullopt;
        }
        return (immediate(upper) << 16) + static_cast<std::uint32_t>(static_cast<std::int16_t>(immediate(lower)));
    }

    // the bytes PRELOAD.BIN copies to target: one pair making the target in a0, right after it the pair making the source in a1
    std::string copied_to(const std::string& preload, const std::uint32_t target, const size_t length) {
        std::optional<size_t> found;
        for (size_t offset = 0; offset + 8 <= preload.size(); offset += 4) {
            if (address_made(preload, offset, a0) == target) {
                if (found) {
                    throw std::runtime_error("PRELOAD.BIN addresses a save key twice");
                }
                found = offset;
            }
        }
        if (!found) {
            throw iso::iso_error(iso::iso_error::reason::not_fucomplete, "PRELOAD.BIN copies no western save key, it is not the FUComplete one this program knows");
        }
        const std::optional<std::uint32_t> source = address_made(preload, *found + 8, a1);
        if (!source || *source < preload_base) {
            throw std::runtime_error("PRELOAD.BIN copies a save key from no address in the file");
        }
        return slice(preload, "PRELOAD.BIN", *source - preload_base, length);
    }
}

game::save_cipher game::read_save_cipher(const std::string& eboot, const std::string& preload) {
    save_cipher out;
    out.decode_table = slice(eboot, "EBOOT.BIN", decode_table - eboot_base, 256);
    if (std::set<char>(out.decode_table.begin(), out.decode_table.end()).size() != 256) {
        throw std::runtime_error("The decode table of the save in EBOOT.BIN is no permutation");
    }
    out.seed_default_low = constant(eboot, seed_default_low);
    out.seed_default_high = constant(eboot, seed_default_high);
    out.multiplier_low = constant(eboot, multiplier_low);
    out.modulus_low = constant(eboot, modulus_low);
    out.multiplier_high = constant(eboot, multiplier_high);
    out.modulus_high = constant(eboot, modulus_high);
    if (out.modulus_low == 0 || out.modulus_high == 0) {
        throw iso::iso_error(iso::iso_error::reason::not_fucomplete, "The steps of the save key in EBOOT.BIN divide by 0, it is not the code of FUComplete");
    }
    out.japan.psp_key = japan_key(eboot, japan_key_code);
    if (japan_key(eboot, japan_key_copy) != out.japan.psp_key) {
        throw std::runtime_error("EBOOT.BIN builds two different Japanese save keys");
    }
    out.japan.salt = slice(eboot, "EBOOT.BIN", japan_salt - eboot_base, 20);
    out.western.psp_key = copied_to(preload, key_target, 16);
    out.western.salt = copied_to(preload, salt_target, 20);
    return out;
}
