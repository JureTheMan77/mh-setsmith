#include "move_reader.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdlib>
#include <format>
#include <optional>
#include <set>
#include <stdexcept>
#include <utility>

#include "hit_reach.h"

namespace {
    constexpr std::uint32_t task_start = 0x09A5A580;
    constexpr std::uint32_t sub_start = 0x09C14280;
    constexpr std::uint32_t play_function = 0x088D85BC; // (hunter, animation, blend, start)
    constexpr std::uint32_t hit_function = 0x09B5E0F0; // (manager, hunter, record, 0)
    constexpr std::uint32_t hit_table = 0x09BF7168;
    constexpr std::uint32_t hit_record = 24;
    constexpr int hit_count = 110;
    constexpr int full_gauge = 100;
    constexpr int units_in_frame = 2;
    constexpr int step = units_in_frame; // of the game, 30 in a second
    constexpr std::uint32_t at_once_function = 0x09A62A78; // (hunter, group, move, 4), sets the flag 4 at +0x410 too

    constexpr unsigned a1 = 5;
    constexpr unsigned a2 = 6;
    constexpr unsigned a3 = 7;

    // the constant an instruction loads and the register it goes to
    struct loaded_constant {
        unsigned target;
        double value;
    };

    std::optional<loaded_constant> constant_of(const std::uint32_t word) {
        const unsigned operation = word >> 26;
        const unsigned source = word >> 21 & 31;
        const unsigned target = word >> 16 & 31;
        if ((operation == 9 || operation == 13) && source == 0) { // addiu, ori
            return loaded_constant{target, static_cast<double>(static_cast<std::int16_t>(word & 0xFFFF))};
        }
        if (operation == 10) { // slti, the number something is compared with
            return loaded_constant{target, static_cast<double>(static_cast<std::int16_t>(word & 0xFFFF))};
        }
        if (operation == 15) { // lui, the upper half of a float
            return loaded_constant{target, static_cast<double>(std::bit_cast<float>(word << 16))};
        }
        if (operation == 0 && ((word & 63) == 0x21 || (word & 63) == 0x25) && source == 0 && target == 0) { // move of zero
            return loaded_constant{word >> 11 & 31, 0.0};
        }
        return std::nullopt;
    }

    bool is_call(const std::uint32_t word) {
        return word >> 26 == 3;
    }

    // j or beq zero, zero
    bool is_jump(const std::uint32_t word) {
        return word >> 26 == 2 || word >> 16 == 0x1000;
    }

    class code_reader {
    private:
        const game::code_modules& modules;

        [[nodiscard]] const game::loaded_module& module_of(const std::uint32_t address) const {
            if (address < task_start) {
                return modules.eboot;
            }
            return address < sub_start ? modules.task : modules.sub;
        }

    public:
        explicit code_reader(const game::code_modules& modules) : modules(modules) {}

        [[nodiscard]] std::uint32_t word(const std::uint32_t address) const {
            return module_of(address).u32(address);
        }

        [[nodiscard]] double number(const game::place& at) const {
            switch (at.kind) {
                case game::place_kind::byte:
                    return module_of(at.address).u8(at.address);
                case game::place_kind::half:
                    return module_of(at.address).s16(at.address);
                case game::place_kind::real:
                    return static_cast<double>(module_of(at.address).f32(at.address));
                case game::place_kind::instruction:
                case game::place_kind::step:
                case game::place_kind::mask:
                    break;
            }
            const std::uint32_t found = word(at.address);
            if (at.kind == game::place_kind::step) {
                if (found >> 26 != 9 || (found >> 21 & 31) == 0) {
                    throw std::runtime_error(std::format("{:#x} holds {:#010x}, which adds no number", at.address, found));
                }
                return static_cast<std::int16_t>(found & 0xFFFF);
            }
            if (at.kind == game::place_kind::mask) {
                if (found >> 26 != 12) {
                    throw std::runtime_error(std::format("{:#x} holds {:#010x}, which masks nothing", at.address, found));
                }
                return found & 0xFFFF;
            }
            const std::optional<loaded_constant> constant = constant_of(found);
            if (!constant || !std::isfinite(constant->value)) {
                throw std::runtime_error(std::format("{:#x} holds {:#010x}, which loads no number", at.address, found));
            }
            // lui and ori make a float together
            const std::uint32_t after = word(at.address + 4);
            if (found >> 26 == 15 && after >> 26 == 13 && (after >> 21 & 31) == constant->target && (after >> 16 & 31) == constant->target) {
                return static_cast<double>(std::bit_cast<float>(found << 16 | (after & 0xFFFF)));
            }
            return constant->value;
        }

        [[nodiscard]] int whole(const game::place& at) const {
            const double value = number(at);
            if (value != std::floor(value) || std::abs(value) > 10000) {
                throw std::runtime_error(std::format("{:#x} holds {}, which is not a unit, a frame or a count", at.address, value));
            }
            return static_cast<int>(value);
        }

        void expect_call(const std::uint32_t address, const std::uint32_t function) const {
            const std::uint32_t found = word(address);
            // a function can end with a jump to the other one
            if ((!is_call(found) && found >> 26 != 2) || (found & 0x3FFFFFF) << 2 != (function & 0x0FFFFFFF)) {
                throw std::runtime_error(std::format("{:#x} holds {:#010x}, which does not call {:#x}", address, found, function));
            }
        }

        // what a register holds at a call, from the instruction after it or the nearest one before it on the same path
        [[nodiscard]] int argument(const std::uint32_t call, const unsigned target) const {
            const auto value_at = [&](const std::uint32_t address) -> std::optional<int> {
                const std::optional<loaded_constant> found = constant_of(word(address));
                return found && found->target == target ? std::optional(whole(address)) : std::nullopt;
            };
            if (const std::optional<int> value = value_at(call + 4)) {
                return *value;
            }
            for (std::uint32_t address = call - 4; address > call - 4 * 16; address -= 4) {
                // the instruction after a call or a jump belongs to it
                if (is_call(word(address - 4)) || is_jump(word(address - 4))) {
                    break;
                }
                if (const std::optional<int> value = value_at(address)) {
                    return *value;
                }
            }
            throw std::runtime_error(std::format("The call at {:#x} has no constant in register {}", call, target));
        }
    };

    struct piece {
        int animation;
        int offset; // where it starts in the move
        int blend; // the animation stands that long first
        int start;
        int end; // both in units of the animation
        bool looped;

        bool whole; // up to the end of the animation, the game sees that a step later

        [[nodiscard]] int length() const {
            return blend + end - start + (whole ? step : 0);
        }

        [[nodiscard]] int time_of(const int unit) const {
            return offset + blend + std::max(unit - start, 0);
        }
    };

    game::animation_length length_of(const game::animation_packs& animations, const int weapon_class, const int number) {
        const auto pack = animations.find(number < game::first_class_animation ? game::shared_animations : weapon_class);
        if (pack == animations.end() || !pack->second.contains(number)) {
            throw std::runtime_error(std::format("There is no animation {}", number));
        }
        return pack->second.at(number);
    }

    piece read_piece(const code_reader& code, const game::animation_packs& animations, const int weapon_class, const game::piece_source& source, const int offset) {
        code.expect_call(source.call, play_function);
        const auto argument = [&](const game::place& given, const unsigned target) { return given.given() ? code.whole(given) : code.argument(source.call, target); };
        const int animation = argument(source.animation, a1);
        const auto [length, again] = length_of(animations, weapon_class, animation);
        piece out{animation, offset, std::abs(argument(source.blend, a2)), argument(source.start, a3), length, false, true};
        if (source.frames.given()) {
            out.end = out.start + units_in_frame * (code.whole(source.frames) + (source.lands ? 1 : 0));
            out.looped = true;
            out.whole = false;
        }
        else if (source.rise.given()) {
            out.end = out.start + units_in_frame * static_cast<int>(std::lround(2 * code.number(source.rise) / -code.number(source.fall)));
            out.looped = true;
            out.whole = false;
        }
        else if (source.until.given()) {
            out.end = code.whole(source.until);
            out.whole = false;
        }
        if (source.times > 1) {
            out.end += (source.times - 1) * (out.end - again + step);
            out.looped = true;
        }
        if (out.start < 0 || out.end <= out.start || (!out.looped && out.end > length)) {
            throw std::runtime_error(std::format("The piece at {:#x} goes from {} to {} in an animation of {} units", source.call, out.start, out.end, length));
        }
        return out;
    }

    int time_in(const piece& one, const int unit, const std::uint32_t address) {
        if (unit < 0 || unit > one.end) {
            throw std::runtime_error(std::format("{:#x} gives the unit {}, the piece ends at {}", address, unit, one.end));
        }
        return one.time_of(unit);
    }

    // poses is null for a class without them
    game::move_hit read_hit(const code_reader& code, const game::code_modules& modules, const game::hunter_poses* poses, const std::vector<piece>& pieces, const game::hit_source& source) {
        const piece& one = pieces.at(source.piece);
        const int trigger = source.at.given() ? code.whole(source.at) : one.start;
        if (source.kind != game::hit_kind::blade) {
            return {source.kind, time_in(one, trigger, source.at.address), 0, 0, 0, 100, true};
        }
        int number = 0;
        if (source.record.kind == game::place_kind::instruction) {
            code.expect_call(source.record.address, hit_function);
            number = code.argument(source.record.address, a2);
        }
        else {
            number = code.whole(source.record);
        }
        if (number < 0 || number >= hit_count) {
            throw std::runtime_error(std::format("{:#x} gives the hit {}, which the game does not have", source.record.address, number));
        }
        // the byte 21 is how long the swing is early, the byte 22 how long it is good after that
        constexpr int never = 255;
        const std::uint32_t record = hit_table + hit_record * static_cast<std::uint32_t>(number);
        const int power = modules.task.u8(record + 2);
        if (power == 0) {
            throw std::runtime_error(std::format("The hit {} at {:#x} has no power", number, source.record.address));
        }
        const int unit = std::max(trigger, modules.task.u8(record));
        return {game::hit_kind::blade, time_in(one, unit, source.record.address), power, modules.task.u8(record + 16), modules.task.u8(record + 17),
                source.factor.given() ? code.whole(source.factor) : 100, modules.task.u8(record + 21) != never && modules.task.u8(record + 22) > 0, modules.task.u8(record + 20),
                poses != nullptr ? std::optional(game::hit_top(modules.task, *poses, number, one.animation, unit)) : std::nullopt};
    }

    game::move_next read_next(const code_reader& code, const std::vector<piece>& pieces, const game::next_source& source) {
        game::move_next out{source.name, 0, source.charge.given() ? code.whole(source.charge) : 0, 0, full_gauge};
        if (source.at_once != 0) {
            code.expect_call(source.at_once, at_once_function);
        }
        // the idle stance begins by itself
        const int begins = source.at_once != 0 || source.name == "idle" ? 0 : step;
        if (pieces.empty()) {
            out.at = (source.from.given() ? code.whole(source.from) : step) + begins;
        }
        else {
            const piece& one = source.piece == game::last_piece ? pieces.back() : pieces.at(source.piece);
            out.at = begins;
            if (source.from.given()) {
                const int from = code.whole(source.from);
                // the animation has to begin before its unit is asked
                out.at += std::max(time_in(one, source.before_end ? one.end - from : from, source.from.address), one.offset + one.blend + step);
            }
            else {
                out.at += one.offset + one.length();
            }
        }
        if (source.spirit.given()) {
            const int needed = code.whole(source.spirit);
            (source.spirit_missing ? out.spirit_to : out.spirit_from) = source.spirit_missing ? needed - 1 : needed;
        }
        return out;
    }

    game::move read_move(const code_reader& code, const game::code_modules& modules, const game::animation_packs& animations, const game::pose_packs& poses, const game::move_source& source) {
        const auto of_class = poses.find(source.weapon_class);
        const game::hunter_poses* const own = of_class == poses.end() ? nullptr : &of_class->second;
        std::vector<piece> pieces;
        int length = 0;
        for (const game::piece_source& one : source.pieces) {
            pieces.push_back(read_piece(code, animations, source.weapon_class, one, length));
            length += pieces.back().length();
        }
        game::move out{source.weapon_class, source.name, source.label, length, source.spirit.given() ? -code.whole(source.spirit) : 0, source.bounces, {}, {}};
        for (const game::hit_source& one : source.hits) {
            out.hits.push_back(read_hit(code, modules, own, pieces, one));
        }
        for (const game::next_source& one : source.next) {
            out.next.push_back(read_next(code, pieces, one));
            out.length = std::max(out.length, out.next.back().at);
        }
        std::ranges::sort(out.hits, {}, &game::move_hit::at);
        return out;
    }
}

std::vector<game::move> game::read_moves(const code_modules& modules, const animation_packs& animations, const pose_packs& poses, const std::vector<move_source>& sources) {
    const code_reader code(modules);
    std::vector<move> out;
    std::set<std::pair<int, std::string>> names;
    for (const move_source& source : sources) {
        try {
            if (!names.emplace(source.weapon_class, source.name).second) {
                throw std::runtime_error("The name is there twice");
            }
            out.push_back(read_move(code, modules, animations, poses, source));
        }
        catch (const std::exception& error) {
            throw std::runtime_error(std::format("The move {} of class {}: {}", source.name, source.weapon_class, error.what()));
        }
    }
    for (const move& one : out) {
        for (const move_next& next : one.next) {
            if (!names.contains({one.weapon_class, next.name})) {
                throw std::runtime_error(std::format("The move {} of class {} leads to {}, which is not there", one.name, one.weapon_class, next.name));
            }
        }
    }
    return out;
}

std::vector<game::code_value> game::read_code_values(const code_modules& modules, const std::vector<code_value_source>& sources) {
    const code_reader code(modules);
    std::vector<code_value> out;
    std::set<std::string> names;
    for (const code_value_source& source : sources) {
        try {
            if (!names.insert(source.name).second) {
                throw std::runtime_error("The name is there twice");
            }
            out.push_back({source.name, code.number(source.at)});
        }
        catch (const std::exception& error) {
            throw std::runtime_error(std::format("The value {}: {}", source.name, error.what()));
        }
    }
    return out;
}

std::vector<game::code_value> game::read_busy_frames(const code_modules& modules, const animation_packs& animations, const std::vector<busy_source>& sources) {
    const code_reader code(modules);
    std::vector<code_value> out;
    for (const busy_source& source : sources) {
        try {
            int length = 0;
            for (const piece_source& one : source.pieces) {
                length += read_piece(code, animations, source.weapon_class, one, length).length();
            }
            out.push_back({source.name, static_cast<double>(length) / units_in_frame});
        }
        catch (const std::exception& error) {
            throw std::runtime_error(std::format("The value {}: {}", source.name, error.what()));
        }
    }
    return out;
}
