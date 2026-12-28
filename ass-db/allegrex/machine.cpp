#include "machine.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstddef>
#include <format>
#include <limits>
#include <new>
#include <stdexcept>
#include <utility>

namespace {
    // calls come back here, nothing of the game is there
    constexpr std::uint32_t way_out = 0x08000010;
    constexpr std::size_t result = 2;
    constexpr std::size_t first_argument = 4;
    constexpr std::size_t most_arguments = 8;
    constexpr std::size_t stack_pointer = 29;
    constexpr std::size_t return_address = 31;
    constexpr std::uint32_t room_on_stack = 64;
    constexpr std::uint32_t condition_bit = 1U << 23;

    std::int32_t with_sign(const std::uint32_t value) { return static_cast<std::int32_t>(value); }

    std::uint32_t extended(const std::uint32_t half) {
        return static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(half)));
    }

    std::uint32_t low_bits(const std::uint32_t count) { return count >= 32 ? ~0U : (1U << count) - 1; }

    std::uint32_t turned_around(std::uint32_t value) {
        std::uint32_t out = 0;
        for (int bit = 0; bit < 32; bit++, value >>= 1) {
            out = out << 1 | (value & 1);
        }
        return out;
    }

    float whole(const double value) {
        if (std::isnan(value) || value >= std::numeric_limits<std::int32_t>::max()) {
            return std::bit_cast<float>(std::numeric_limits<std::int32_t>::max());
        }
        return std::bit_cast<float>(value <= std::numeric_limits<std::int32_t>::min() ? std::numeric_limits<std::int32_t>::min() : static_cast<std::int32_t>(value));
    }
}

enum class allegrex::machine::operation : std::uint8_t {
    not_decoded, page_end, way_out, hooked,
    // the ones that change the place, up to jump_last
    jump, jump_and_link, jump_register, jump_register_and_link, branch_equal, branch_equal_likely, branch_not_equal, branch_not_equal_likely, branch_not_above, branch_not_above_likely, branch_above, branch_above_likely,
    branch_by_sign, branch_by_float, branch_by_vector, jump_last = branch_by_vector,
    unknown, nothing, shift_left, shift_right, shift_right_signed, rotate, shift_left_by, shift_right_by, shift_right_signed_by, rotate_by, move_if_zero, move_if_not_zero, from_high, to_high, from_low, to_low, leading_zeros, leading_ones,
    multiply, multiply_unsigned, divide, divide_unsigned, multiply_add, multiply_add_unsigned, multiply_subtract, multiply_subtract_unsigned, add, subtract, bits_and, bits_or, bits_xor, bits_nor, less, less_unsigned, larger_of,
    smaller_of, add_constant, less_constant, less_constant_unsigned, and_constant, or_constant, xor_constant, load_upper, extract, insert, swap_in_halves, swap_all, extend_byte, extend_half, reverse_bits,
    load_byte, load_byte_unsigned, load_half, load_half_unsigned, load_word, load_left, load_right, store_byte, store_half, store_word, store_left, store_right,
    load_float, store_float, load_element, store_element, load_quad, store_quad, load_part_of_quad, store_part_of_quad,
    vector_to_general, general_to_vector, vector, float_add, float_subtract, float_multiply, float_move, float_arithmetic, float_from_whole, float_to_general, control_to_general, general_to_float, general_to_control
};

allegrex::machine::machine() : memory(static_cast<std::uint8_t*>(std::calloc(memory_size, 1))), decoded(memory_size / page_size) {
    // calloc leaves the pages that nobody touches to the system
    if (!memory) {
        throw std::bad_alloc();
    }
}

void allegrex::machine::load(const std::uint32_t address, const std::string_view bytes) {
    if (bytes.empty()) {
        return;
    }
    if (bytes.size() > memory_size) {
        fail_outside(address);
    }
    const auto length = static_cast<std::uint32_t>(bytes.size());
    const std::uint32_t offset = checked_offset(address, length);
    std::ranges::copy(bytes, reinterpret_cast<char*>(memory.get() + offset));
    forget(offset, length);
}

void allegrex::machine::hook(const std::uint32_t address, hook_function work) {
    hooks.insert_or_assign(address, switchable_hook{std::move(work), true});
    forget(checked_offset(address, 4), 4);
}

void allegrex::machine::set_hook(const std::uint32_t address, const bool on) {
    hooks.at(address).on = on;
    forget(checked_offset(address, 4), 4);
}

std::uint32_t allegrex::machine::call(const std::uint32_t address, const std::initializer_list<std::uint32_t> arguments, const std::uint64_t most_steps) {
    if (arguments.size() > most_arguments) {
        throw std::runtime_error("A function of the game takes at most eight arguments in registers");
    }
    // a hook goes on where it was, also after an error
    struct keeper {
        machine& of;
        std::uint32_t stack;
        std::uint32_t back;
        std::uint32_t place;
        ~keeper() {
            of.registers[stack_pointer] = stack;
            of.registers[return_address] = back;
            of.place = place;
        }
    };
    const keeper before{*this, registers[stack_pointer], registers[return_address], place};
    std::ranges::copy(arguments, registers.begin() + first_argument);
    registers[stack_pointer] -= room_on_stack;
    registers[return_address] = way_out;
    place = address;
    run(most_steps);
    return registers[result];
}

void allegrex::machine::fail_outside(const std::uint32_t address) const {
    throw std::runtime_error(std::format("The address {:#x} is outside the memory of the console, the code is at {:#x}", address, place));
}

void allegrex::machine::fail_unknown(const std::uint32_t word) const {
    throw std::runtime_error(std::format("Unknown instruction {:#010x} at {:#x}", word, place));
}

void allegrex::machine::fail_endless() const {
    throw std::runtime_error(std::format("The function of the game does not end, the code is at {:#x}", place));
}

void allegrex::machine::fail_two_jumps(const std::uint32_t from) const {
    throw std::runtime_error(std::format("A jump follows a jump at {:#x}", from));
}

void allegrex::machine::check_empty(const std::uint32_t address, const std::uint32_t length) const {
    if (length > empty || address > empty - length) {
        fail_outside(address);
    }
}

std::uint32_t allegrex::machine::checked_offset(const std::uint32_t address, const std::uint32_t length) const {
    const std::uint32_t offset = offset_of(address);
    if (!is_inside(offset, length)) {
        fail_outside(address);
    }
    return offset;
}

void allegrex::machine::forget(const std::uint32_t offset, const std::uint32_t length) {
    for (std::uint32_t at = offset / 4; at <= (offset + length - 1) / 4; at++) {
        if (const auto& there = decoded[at / (page_size / 4)]) {
            (*there)[at % (page_size / 4)].kind = operation::not_decoded;
        }
    }
}

allegrex::machine::instruction* allegrex::machine::fetch(const std::uint32_t address) {
    const std::uint32_t offset = offset_of(address);
    if (!is_inside(offset, 4)) [[unlikely]] {
        fail_outside(address);
    }
    const std::unique_ptr<page>& there = decoded[offset / page_size];
    return (there ? *there : make_page(offset)).data() + offset % page_size / 4;
}

allegrex::machine::page& allegrex::machine::make_page(const std::uint32_t offset) {
    std::unique_ptr<page>& there = decoded[offset / page_size];
    there = std::make_unique<page>();
    std::uint32_t address = memory_start + offset / page_size * page_size;
    for (instruction& one : *there) {
        one.address = address;
        address += 4;
    }
    there->back().kind = operation::page_end;
    return *there;
}

void allegrex::machine::decode_at(instruction& there) const {
    const std::uint32_t address = there.address;
    const auto found = hooks.find(address);
    if (address == way_out) {
        there.kind = operation::way_out;
    }
    else if (found != hooks.end() && found->second.on) {
        there.kind = operation::hooked;
    }
    else {
        there = decode(read<std::uint32_t>(address), address);
    }
}

allegrex::machine::instruction allegrex::machine::decode(const std::uint32_t word, const std::uint32_t address) {
    const operation kind = operation_of(word);
    instruction out{kind, static_cast<std::uint8_t>(word >> 21 & 31), static_cast<std::uint8_t>(word >> 16 & 31), static_cast<std::uint8_t>(word >> 11 & 31), static_cast<std::uint8_t>(word >> 6 & 31), extended(word), address};
    switch (kind) {
        case operation::unknown:
        case operation::jump:
        case operation::jump_and_link:
        case operation::branch_by_vector:
        case operation::vector:
        case operation::float_arithmetic:
        case operation::vector_to_general:
        case operation::general_to_vector:
            out.value = word;
            break;
        case operation::and_constant:
        case operation::or_constant:
        case operation::xor_constant:
            out.value = word & 0xFFFF;
            break;
        case operation::load_upper:
            out.value = word << 16;
            break;
        // the lowest two bits belong to the number of the register
        case operation::load_element:
        case operation::store_element:
            out.value = extended(word & 0xFFFC);
            out.t = static_cast<std::uint8_t>(out.t | (word & 3) << 5);
            break;
        case operation::load_quad:
        case operation::store_quad:
        case operation::load_part_of_quad:
        case operation::store_part_of_quad:
            out.value = extended(word & 0xFFFC);
            out.t = static_cast<std::uint8_t>(out.t | (word & 1) << 5);
            out.d = static_cast<std::uint8_t>(word >> 1 & 1);
            break;
        default:
            break;
    }
    return out;
}

allegrex::machine::operation allegrex::machine::operation_of(const std::uint32_t word) {
    using enum operation;
    const std::uint32_t s = word >> 21 & 31;
    switch (word >> 26) {
        case 0: return special_operation_of(word);
        // only the forms with bits 0, 1 and 4 of the field are there
        case 1: return (word >> 16 & 0xC) == 0 ? branch_by_sign : unknown;
        case 2: return jump;
        case 3: return jump_and_link;
        case 4: return branch_equal;
        case 5: return branch_not_equal;
        case 6: return branch_not_above;
        case 7: return branch_above;
        case 8:
        case 9: return add_constant;
        case 10: return less_constant;
        case 11: return less_constant_unsigned;
        case 12: return and_constant;
        case 13: return or_constant;
        case 14: return xor_constant;
        case 15: return load_upper;
        case 17: return float_operation_of(word);
        case 18: return s == 3 ? vector_to_general : s == 7 ? general_to_vector : s == 8 ? branch_by_vector : unknown;
        case 20: return branch_equal_likely;
        case 21: return branch_not_equal_likely;
        case 22: return branch_not_above_likely;
        case 23: return branch_above_likely;
        case 24:
        case 25:
        case 27:
        case 52:
        case 55:
        case 60: return vector;
        case 31:
            switch (word & 63) {
                case 0: return extract;
                case 4: return insert;
                case 32:
                    switch (word >> 6 & 31) {
                        case 2: return swap_in_halves;
                        case 3: return swap_all;
                        case 16: return extend_byte;
                        case 20: return reverse_bits;
                        case 24: return extend_half;
                        default: return unknown;
                    }
                default: return unknown;
            }
        case 32: return load_byte;
        case 33: return load_half;
        case 34: return load_left;
        case 35: return load_word;
        case 36: return load_byte_unsigned;
        case 37: return load_half_unsigned;
        case 38: return load_right;
        case 40: return store_byte;
        case 41: return store_half;
        case 42: return store_left;
        case 43: return store_word;
        case 46: return store_right;
        case 47: return nothing; // cache
        case 49: return load_float;
        case 50: return load_element;
        case 53: return load_part_of_quad;
        case 54: return load_quad;
        case 57: return store_float;
        case 58: return store_element;
        case 61: return store_part_of_quad;
        case 62: return store_quad;
        // vnop, vsync, vflush
        case 63: return word == 0xFFFF0000 || word == 0xFFFF0320 || word == 0xFFFF040D ? nothing : unknown;
        default: return unknown;
    }
}

allegrex::machine::operation allegrex::machine::special_operation_of(const std::uint32_t word) {
    using enum operation;
    switch (word & 63) {
        case 0: return shift_left;
        case 2: return (word >> 21 & 1) != 0 ? rotate : shift_right;
        case 3: return shift_right_signed;
        case 4: return shift_left_by;
        case 6: return (word >> 6 & 1) != 0 ? rotate_by : shift_right_by;
        case 7: return shift_right_signed_by;
        case 8: return jump_register;
        case 9: return jump_register_and_link;
        case 10: return move_if_zero;
        case 11: return move_if_not_zero;
        case 15: return nothing; // sync
        case 16: return from_high;
        case 17: return to_high;
        case 18: return from_low;
        case 19: return to_low;
        case 22: return leading_zeros;
        case 23: return leading_ones;
        case 24: return multiply;
        case 25: return multiply_unsigned;
        case 26: return divide;
        case 27: return divide_unsigned;
        case 28: return multiply_add;
        case 29: return multiply_add_unsigned;
        case 32:
        case 33: return add;
        case 34:
        case 35: return subtract;
        case 36: return bits_and;
        case 37: return bits_or;
        case 38: return bits_xor;
        case 39: return bits_nor;
        case 42: return less;
        case 43: return less_unsigned;
        case 44: return larger_of;
        case 45: return smaller_of;
        case 46: return multiply_subtract;
        case 47: return multiply_subtract_unsigned;
        default: return unknown;
    }
}

allegrex::machine::operation allegrex::machine::float_operation_of(const std::uint32_t word) {
    using enum operation;
    const std::uint32_t function = word & 63;
    switch (word >> 21 & 31) {
        case 0: return float_to_general;
        case 2: return control_to_general;
        case 4: return general_to_float;
        case 6: return general_to_control;
        case 8: return branch_by_float;
        case 16:
            switch (function) {
                case 0: return float_add;
                case 1: return float_subtract;
                case 2: return float_multiply;
                case 6: return float_move;
                default: break;
            }
            return function <= 7 || (function >= 12 && function <= 15) || function == 36 || function >= 48 ? float_arithmetic : unknown;
        case 20: return function == 32 ? float_from_whole : unknown;
        default: return unknown;
    }
}

// what the game does all the time
void allegrex::machine::execute(const instruction& now) {
    using enum operation;
    const std::uint32_t s = registers[now.s];
    const std::uint32_t t = registers[now.t];
    const std::uint32_t address = s + now.value;
    std::uint32_t& to_d = registers[now.d];
    std::uint32_t& to_t = registers[now.t];
    switch (now.kind) {
        case nothing: break;
        case shift_left: to_d = t << now.shift; break;
        case shift_right: to_d = t >> now.shift; break;
        case shift_right_signed: to_d = static_cast<std::uint32_t>(with_sign(t) >> now.shift); break;
        case shift_left_by: to_d = t << (s & 31); break;
        case shift_right_by: to_d = t >> (s & 31); break;
        case move_if_zero: to_d = t == 0 ? s : to_d; break;
        case move_if_not_zero: to_d = t != 0 ? s : to_d; break;
        case from_low: to_d = low; break;
        case add: to_d = s + t; break;
        case subtract: to_d = s - t; break;
        case bits_and: to_d = s & t; break;
        case bits_or: to_d = s | t; break;
        case bits_xor: to_d = s ^ t; break;
        case less: to_d = with_sign(s) < with_sign(t) ? 1 : 0; break;
        case less_unsigned: to_d = s < t ? 1 : 0; break;
        case add_constant: to_t = address; break;
        case less_constant: to_t = with_sign(s) < with_sign(now.value) ? 1 : 0; break;
        case less_constant_unsigned: to_t = s < now.value ? 1 : 0; break;
        case and_constant: to_t = s & now.value; break;
        case or_constant: to_t = s | now.value; break;
        case load_upper: to_t = now.value; break;
        case extract: to_t = s >> now.shift & low_bits(now.d + 1U); break;
        case extend_byte: to_d = static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int8_t>(t))); break;
        case extend_half: to_d = extended(t); break;
        case load_byte: to_t = static_cast<std::uint32_t>(static_cast<std::int32_t>(read<std::int8_t>(address))); break;
        case load_byte_unsigned: to_t = read<std::uint8_t>(address); break;
        case load_half: to_t = static_cast<std::uint32_t>(static_cast<std::int32_t>(read<std::int16_t>(address))); break;
        case load_half_unsigned: to_t = read<std::uint16_t>(address); break;
        case load_word: to_t = read<std::uint32_t>(address); break;
        case store_byte: write<std::uint8_t>(address, static_cast<std::uint8_t>(t)); break;
        case store_half: write<std::uint16_t>(address, static_cast<std::uint16_t>(t)); break;
        case store_word: write<std::uint32_t>(address, t); break;
        case load_float: floats[now.t] = read<float>(address); break;
        case store_float: write<float>(address, floats[now.t]); break;
        case load_element: vectors.element(now.t) = read<float>(address); break;
        case store_element: write<float>(address, vectors.element(now.t)); break;
        case load_quad:
            for (int number = 0; number < 4; number++) {
                vectors.of_quad(now.t, number) = read<float>(address + 4 * static_cast<std::uint32_t>(number));
            }
            break;
        case store_quad:
            for (int number = 0; number < 4; number++) {
                write<float>(address + 4 * static_cast<std::uint32_t>(number), vectors.of_quad(now.t, number));
            }
            break;
        case vector_to_general: to_t = vectors.get_word(now.value & 0xFF); break;
        case general_to_vector: vectors.set_word(now.value & 0xFF, t); break;
        case vector:
            if (!vectors.run(now.value)) [[unlikely]] {
                fail_unknown(now.value);
            }
            break;
        case float_from_whole: floats[now.shift] = static_cast<float>(std::bit_cast<std::int32_t>(floats[now.d])); break;
        case float_to_general: to_t = std::bit_cast<std::uint32_t>(floats[now.d]); break;
        case general_to_float: floats[now.d] = std::bit_cast<float>(t); break;
        case float_add: floats[now.shift] = floats[now.d] + floats[now.t]; break;
        case float_subtract: floats[now.shift] = floats[now.d] - floats[now.t]; break;
        case float_multiply: floats[now.shift] = floats[now.d] * floats[now.t]; break;
        case float_move: floats[now.shift] = floats[now.d]; break;
        default: execute_rare(now); break;
    }
}

void allegrex::machine::run(const std::uint64_t most_steps) {
    // the next one is somewhere else only while the slot after a jump runs
    instruction* now = fetch(place);
    instruction* next = now + 1;
    for (std::uint64_t left = most_steps; left > 0; left--) {
        place = now->address;
        if (now->kind > operation::jump_last) [[likely]] {
            execute(*now);
            registers[0] = 0;
            now = next;
            next = now + 1;
        }
        else if (now->kind >= operation::jump) {
            if (next != now + 1) [[unlikely]] {
                fail_two_jumps(place);
            }
            const branch decision = decide(*now);
            registers[0] = 0;
            if (decision.taken) {
                now = next;
                next = fetch(decision.to);
            }
            else if (decision.likely) {
                now = fetch(place + 8);
                next = now + 1;
            }
            else {
                now = next;
                next = now + 1;
            }
        }
        else if (now->kind == operation::not_decoded) {
            decode_at(*now);
        }
        else if (now->kind == operation::page_end) {
            const bool straight = next == now + 1;
            now = fetch(place);
            next = straight ? now + 1 : next;
        }
        else if (now->kind == operation::hooked) {
            if (next != now + 1) [[unlikely]] {
                fail_two_jumps(place);
            }
            const std::uint32_t back = registers[return_address];
            // a copy, because the work may set another hook
            const hook_function work = hooks.at(place).work;
            work(*this);
            now = fetch(back);
            next = now + 1;
        }
        else {
            return;
        }
    }
    fail_endless();
}

allegrex::machine::branch allegrex::machine::decide(const instruction& now) {
    using enum operation;
    const std::uint32_t from = now.address;
    const std::uint32_t s = registers[now.s];
    const std::uint32_t t = registers[now.t];
    std::uint32_t to = from + 4 + (now.value << 2);
    bool taken = true;
    bool likely = false;
    switch (now.kind) {
        case jump_and_link:
            registers[return_address] = from + 8;
            [[fallthrough]];
        case operation::jump:
            to = (from & 0xF0000000) | (now.value & 0x03FFFFFF) << 2;
            break;
        case jump_register_and_link:
            registers[now.d] = from + 8;
            [[fallthrough]];
        case jump_register:
            to = s;
            break;
        case branch_equal_likely:
            likely = true;
            [[fallthrough]];
        case branch_equal:
            taken = s == t;
            break;
        case branch_not_equal_likely:
            likely = true;
            [[fallthrough]];
        case branch_not_equal:
            taken = s != t;
            break;
        case branch_not_above_likely:
            likely = true;
            [[fallthrough]];
        case branch_not_above:
            taken = with_sign(s) <= 0;
            break;
        case branch_above_likely:
            likely = true;
            [[fallthrough]];
        case branch_above:
            taken = with_sign(s) > 0;
            break;
        case branch_by_sign:
            taken = (with_sign(s) >= 0) == ((now.t & 1) != 0);
            likely = (now.t & 2) != 0;
            if ((now.t & 16) != 0) {
                registers[return_address] = from + 8;
            }
            break;
        case branch_by_float:
            taken = float_condition == ((now.t & 1) != 0);
            likely = (now.t & 2) != 0;
            break;
        default:
            to = from + 4 + (extended(now.value) << 2);
            taken = vectors.get_condition(now.value >> 18 & 7) == ((now.t & 1) != 0);
            likely = (now.t & 2) != 0;
            break;
    }
    return {taken, likely, to};
}

void allegrex::machine::execute_rare(const instruction& now) {
    using enum operation;
    const std::uint32_t s = registers[now.s];
    const std::uint32_t t = registers[now.t];
    const std::uint32_t address = s + now.value;
    std::uint32_t& to_d = registers[now.d];
    std::uint32_t& to_t = registers[now.t];
    const auto put_product = [this](const std::uint64_t product) {
        low = static_cast<std::uint32_t>(product);
        high = static_cast<std::uint32_t>(product >> 32);
    };
    const auto accumulated = [this] { return static_cast<std::uint64_t>(high) << 32 | low; };
    const auto signed_product = [&] { return static_cast<std::uint64_t>(static_cast<std::int64_t>(with_sign(s)) * with_sign(t)); };
    const auto unsigned_product = [&] { return static_cast<std::uint64_t>(s) * t; };
    switch (now.kind) {
        case rotate: to_d = std::rotr(t, now.shift); break;
        case shift_right_signed_by: to_d = static_cast<std::uint32_t>(with_sign(t) >> (s & 31)); break;
        case rotate_by: to_d = std::rotr(t, static_cast<int>(s & 31)); break;
        case from_high: to_d = high; break;
        case to_high: high = s; break;
        case to_low: low = s; break;
        case leading_zeros: to_d = static_cast<std::uint32_t>(std::countl_zero(s)); break;
        case leading_ones: to_d = static_cast<std::uint32_t>(std::countl_one(s)); break;
        case multiply: put_product(signed_product()); break;
        case multiply_unsigned: put_product(unsigned_product()); break;
        case multiply_add: put_product(accumulated() + signed_product()); break;
        case multiply_add_unsigned: put_product(accumulated() + unsigned_product()); break;
        case multiply_subtract: put_product(accumulated() - signed_product()); break;
        case multiply_subtract_unsigned: put_product(accumulated() - unsigned_product()); break;
        case divide:
            if (t == 0) {
                low = with_sign(s) < 0 ? 1 : ~0U;
                high = s;
            }
            else if (t == ~0U) {
                low = 0U - s; // the least number has no opposite and stays
                high = 0;
            }
            else {
                low = static_cast<std::uint32_t>(with_sign(s) / with_sign(t));
                high = static_cast<std::uint32_t>(with_sign(s) % with_sign(t));
            }
            break;
        case divide_unsigned:
            low = t == 0 ? ~0U : s / t;
            high = t == 0 ? s : s % t;
            break;
        case bits_nor: to_d = ~(s | t); break;
        case larger_of: to_d = with_sign(s) > with_sign(t) ? s : t; break;
        case smaller_of: to_d = with_sign(s) < with_sign(t) ? s : t; break;
        case xor_constant: to_t = s ^ now.value; break;
        case insert: {
            const std::uint32_t bits = low_bits(now.d + 1U - now.shift) << now.shift;
            to_t = (t & ~bits) | (s << now.shift & bits);
            break;
        }
        case swap_in_halves: to_d = (t & 0xFF00FF00) >> 8 | (t & 0x00FF00FF) << 8; break;
        case swap_all: to_d = std::byteswap(t); break;
        case reverse_bits: to_d = turned_around(t); break;
        case load_left: {
            const std::uint32_t bits = (address & 3) * 8;
            to_t = (t & 0x00FFFFFFU >> bits) | read<std::uint32_t>(address & ~3U) << (24 - bits);
            break;
        }
        case load_right: {
            const std::uint32_t bits = (address & 3) * 8;
            to_t = (t & 0xFFFFFF00U << (24 - bits)) | read<std::uint32_t>(address & ~3U) >> bits;
            break;
        }
        case store_left: {
            const std::uint32_t bits = (address & 3) * 8;
            write<std::uint32_t>(address & ~3U, t >> (24 - bits) | (read<std::uint32_t>(address & ~3U) & 0xFFFFFF00U << bits));
            break;
        }
        case store_right: {
            const std::uint32_t bits = (address & 3) * 8;
            write<std::uint32_t>(address & ~3U, t << bits | (read<std::uint32_t>(address & ~3U) & 0x00FFFFFFU >> (24 - bits)));
            break;
        }
        case load_part_of_quad: move_part_of_quad(now, false); break;
        case store_part_of_quad: move_part_of_quad(now, true); break;
        case float_arithmetic: execute_float(now); break;
        case control_to_general: to_t = (float_control & ~condition_bit) | (float_condition ? condition_bit : 0); break;
        case general_to_control:
            float_control = t;
            float_condition = (t & condition_bit) != 0;
            break;
        default: fail_unknown(now.value);
    }
}

void allegrex::machine::execute_float(const instruction& now) {
    const float a = floats[now.d];
    const float b = floats[now.t];
    float& out = floats[now.shift];
    const std::uint32_t function = now.value & 63;
    if (function >= 48) {
        const bool unordered = std::isnan(a) || std::isnan(b);
        float_condition = ((function & 1) != 0 && unordered) || ((function & 2) != 0 && a == b) || ((function & 4) != 0 && a < b);
        return;
    }
    // round, truncate, up and down, cvt.w takes the way from the control register
    switch (function == 36 ? 12 + (float_control & 3) : function) {
        case 3: out = a / b; break;
        case 4: out = std::sqrt(a); break;
        case 5: out = std::fabs(a); break;
        case 7: out = -a; break;
        case 12: out = whole(std::nearbyint(static_cast<double>(a))); break;
        case 13: out = whole(std::trunc(static_cast<double>(a))); break;
        case 14: out = whole(std::ceil(static_cast<double>(a))); break;
        default: out = whole(std::floor(static_cast<double>(a))); break;
    }
}

// lvl.q, lvr.q, svl.q and svr.q: the part of a quad on one side of the address
void allegrex::machine::move_part_of_quad(const instruction& now, const bool to_memory) {
    const std::uint32_t address = registers[now.s] + now.value;
    const int before = static_cast<int>(address >> 2 & 3);
    const bool right = now.d != 0;
    for (int number = 0; number < (right ? 4 - before : before + 1); number++) {
        const auto distance = 4 * static_cast<std::uint32_t>(number);
        const std::uint32_t at = right ? address + distance : address - distance;
        float& element = vectors.of_quad(now.t, right ? number : 3 - number);
        if (to_memory) {
            write<float>(at, element);
        }
        else {
            element = read<float>(at);
        }
    }
}
