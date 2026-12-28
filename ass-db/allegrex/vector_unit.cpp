#include "vector_unit.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstddef>
#include <limits>
#include <numbers>

#include "exact_math.h"

namespace {
    constexpr std::size_t registers = 128;
    constexpr std::size_t sizes = 4;

    // The number of a register holds its matrix, column and first row. Vectors of two and more can also lie along the rows.
    // This is the element at one place of one of the vectors of a matrix of the size.
    constexpr std::uint8_t place_of(const std::uint32_t number, const std::uint32_t size, const std::uint32_t line, const std::uint32_t place) {
        const std::uint32_t matrix = number >> 2 & 7;
        const std::uint32_t column = number & 3;
        if (size == 1) {
            return static_cast<std::uint8_t>(matrix * 16 + column * 4 + (number >> 5 & 3));
        }
        const std::uint32_t row = size == 3 ? number >> 6 & 1 : number >> 5 & 2;
        const std::uint32_t across = (column + line) & 3;
        const std::uint32_t along = (row + place) & 3;
        const bool turned = (number >> 5 & 1) != 0;
        return static_cast<std::uint8_t>(matrix * 16 + (turned ? along * 4 + across : across * 4 + along));
    }

    using place_table = std::array<std::array<std::array<std::uint8_t, 4>, registers>, sizes + 1>;

    constexpr place_table places = [] {
        place_table out{};
        for (std::uint32_t size = 1; size <= sizes; size++) {
            for (std::uint32_t number = 0; number < registers; number++) {
                for (std::uint32_t place = 0; place < size; place++) {
                    out.at(size).at(number).at(place) = place_of(number, size, 0, place);
                }
            }
        }
        return out;
    }();

    constexpr int size_of(const std::uint32_t instruction) {
        return static_cast<int>(1 + (instruction >> 7 & 1) + 2 * (instruction >> 15 & 1));
    }

    constexpr std::uint32_t target(const std::uint32_t instruction) { return instruction & 0x7F; }
    constexpr std::uint32_t first(const std::uint32_t instruction) { return instruction >> 8 & 0x7F; }
    constexpr std::uint32_t second(const std::uint32_t instruction) { return instruction >> 16 & 0x7F; }

    float clamped(const float value, const float least) {
        return value <= least ? least : value > 1 ? 1 : value;
    }

    float sign_of(const float value) {
        return static_cast<float>(value > 0) - static_cast<float>(value < 0);
    }

    float sine_of(const float angle) { return static_cast<float>(allegrex::sine(angle)); }
    float cosine_of(const float angle) { return static_cast<float>(allegrex::cosine(angle)); }

    // the swaps, sizes, constants and signs that vpfxs and vpfxt put before the next instruction
    std::array<float, 4> prefixed(const std::array<float, 4>& value, const std::uint32_t prefix) {
        constexpr std::array<float, 8> constants = {0, 1, 2, 0.5F, 3, 1 / 3.0F, 0.25F, 1 / 6.0F};
        std::array<float, 4> out{};
        for (std::uint32_t place = 0; place < 4; place++) {
            const std::uint32_t from = prefix >> 2 * place & 3;
            const bool size_only = (prefix >> (8 + place) & 1) != 0;
            const bool constant = (prefix >> (12 + place) & 1) != 0;
            const bool negative = (prefix >> (16 + place) & 1) != 0;
            const float one = constant ? constants[from + (size_only ? 4 : 0)] : size_only ? std::fabs(value[from]) : value[from];
            out[place] = negative ? -one : one;
        }
        return out;
    }

    float from_half(const std::uint32_t half) {
        const std::uint32_t sign = (half & 0x8000) << 16;
        const std::uint32_t exponent = half >> 10 & 31;
        const std::uint32_t fraction = half & 0x3FF;
        if (exponent == 0) {
            const float size = std::ldexp(static_cast<float>(fraction), -24);
            return sign != 0 ? -size : size;
        }
        return std::bit_cast<float>(sign | (exponent == 31 ? 0xFF : exponent + 112) << 23 | fraction << 13);
    }

    std::int32_t to_whole(const double value) {
        constexpr double most = std::numeric_limits<std::int32_t>::max();
        constexpr double least = std::numeric_limits<std::int32_t>::min();
        if (std::isnan(value) || value >= most) {
            return std::numeric_limits<std::int32_t>::max();
        }
        return value <= least ? std::numeric_limits<std::int32_t>::min() : static_cast<std::int32_t>(value);
    }

    bool holds(const std::uint32_t condition, const float a, const float b) {
        switch (condition) {
            case 0: return false;
            case 1: return a == b;
            case 2: return a < b;
            case 3: return a <= b;
            case 4: return true;
            case 5: return a != b;
            case 6: return a >= b;
            case 7: return a > b;
            case 8: return a == 0;
            case 9: return std::isnan(a);
            case 10: return std::isinf(a);
            case 11: return !std::isfinite(a);
            case 12: return a != 0;
            case 13: return !std::isnan(a);
            case 14: return !std::isinf(a);
            default: return std::isfinite(a);
        }
    }
}

void allegrex::vector_unit::drop_prefixes() {
    control[0] = no_prefix;
    control[1] = no_prefix;
    control[2] = 0;
}

allegrex::vector_unit::vector allegrex::vector_unit::get(const std::uint32_t number, const int size) const {
    const auto& from = places[static_cast<std::size_t>(size)][number];
    return {elements[from[0]], size > 1 ? elements[from[1]] : 0, size > 2 ? elements[from[2]] : 0, size > 3 ? elements[from[3]] : 0};
}

allegrex::vector_unit::vector allegrex::vector_unit::first_operand(const std::uint32_t instruction, const int size) const {
    const vector value = get(first(instruction), size);
    return control[0] == no_prefix ? value : prefixed(value, control[0]);
}

allegrex::vector_unit::vector allegrex::vector_unit::second_operand(const std::uint32_t instruction, const int size) const {
    const vector value = get(second(instruction), size);
    return control[1] == no_prefix ? value : prefixed(value, control[1]);
}

void allegrex::vector_unit::put(const std::uint32_t number, const int size, const vector& value) {
    if (control[2] != 0) [[unlikely]] {
        put_with_prefix(number, size, value);
    }
    else {
        const auto& to = places[static_cast<std::size_t>(size)][number];
        for (std::size_t place = 0; place < static_cast<std::size_t>(size); place++) {
            elements[to[place]] = value[place];
        }
    }
    drop_prefixes();
}

bool allegrex::vector_unit::run(const std::uint32_t instruction) {
    switch (instruction >> 26) {
        case 24: return add(instruction);
        case 25: return multiply(instruction);
        case 27: return compare(instruction);
        case 52: return convert(instruction);
        case 55: return prefix(instruction);
        case 60: return with_matrices(instruction);
        default: return false;
    }
}

float& allegrex::vector_unit::element(const std::uint32_t number) {
    return elements[places[1][number & 0x7F][0]];
}

float& allegrex::vector_unit::of_quad(const std::uint32_t number, const int place) {
    return elements[places[4][number & 0x7F][static_cast<std::size_t>(place)]];
}

std::uint32_t allegrex::vector_unit::get_word(const std::uint32_t number) const {
    return number < registers ? std::bit_cast<std::uint32_t>(elements[places[1][number][0]]) : control[number & 15];
}

void allegrex::vector_unit::set_word(const std::uint32_t number, const std::uint32_t value) {
    if (number < registers) {
        element(number) = std::bit_cast<float>(value);
    }
    else {
        control[number & 15] = value;
    }
}

bool allegrex::vector_unit::get_condition(const std::uint32_t number) const {
    return (control[3] >> number & 1) != 0;
}

allegrex::vector_unit::matrix allegrex::vector_unit::get_matrix(const std::uint32_t number, const int size) const {
    matrix out{};
    const auto count = static_cast<std::uint32_t>(size);
    for (std::uint32_t line = 0; line < count; line++) {
        for (std::uint32_t place = 0; place < count; place++) {
            out[line][place] = elements[place_of(number, count, line, place)];
        }
    }
    return out;
}

void allegrex::vector_unit::put_with_prefix(const std::uint32_t number, const int size, const vector& value) {
    const auto& to = places[static_cast<std::size_t>(size)][number];
    for (std::size_t place = 0; place < static_cast<std::size_t>(size); place++) {
        // the prefix of the result can keep an element as it was or cut it to 0..1 or -1..1
        const std::uint32_t cut = control[2] >> 2 * place & 3;
        if ((control[2] >> (8 + place) & 1) == 0) {
            elements[to[place]] = cut == 1 ? clamped(value[place], 0) : cut == 3 ? clamped(value[place], -1) : value[place];
        }
    }
}

void allegrex::vector_unit::put_matrix(const std::uint32_t number, const int size, const matrix& value) {
    const auto count = static_cast<std::uint32_t>(size);
    for (std::uint32_t line = 0; line < count; line++) {
        for (std::uint32_t place = 0; place < count; place++) {
            elements[place_of(number, count, line, place)] = value[line][place];
        }
    }
    drop_prefixes();
}

// vadd, vsub, vdiv
bool allegrex::vector_unit::add(const std::uint32_t instruction) {
    const std::uint32_t kind = instruction >> 23 & 7;
    if (kind != 0 && kind != 1 && kind != 7) {
        return false;
    }
    const int size = size_of(instruction);
    const vector a = first_operand(instruction, size);
    const vector b = second_operand(instruction, size);
    vector out{};
    for (std::size_t place = 0; place < static_cast<std::size_t>(size); place++) {
        out[place] = kind == 0 ? a[place] + b[place] : kind == 1 ? a[place] - b[place] : a[place] / b[place];
    }
    put(target(instruction), size, out);
    return true;
}

// vmul, vdot, vscl, vhdp, vcrs, vdet
bool allegrex::vector_unit::multiply(const std::uint32_t instruction) {
    const std::uint32_t kind = instruction >> 23 & 7;
    if (kind == 3 || kind == 7) {
        return false;
    }
    const int size = size_of(instruction);
    const auto count = static_cast<std::size_t>(size);
    const vector a = first_operand(instruction, size);
    const vector b = second_operand(instruction, kind == 2 ? 1 : size);
    vector out{};
    int width = 1;
    switch (kind) {
        case 0:
        case 2:
            for (std::size_t place = 0; place < count; place++) {
                out[place] = a[place] * b[kind == 0 ? place : 0];
            }
            width = size;
            break;
        case 1:
            for (std::size_t place = 0; place < count; place++) {
                out[0] += a[place] * b[place];
            }
            break;
        case 4:
            for (std::size_t place = 0; place + 1 < count; place++) {
                out[0] += a[place] * b[place];
            }
            out[0] += b[count - 1];
            break;
        case 5:
            out = {a[1] * b[2], a[2] * b[0], a[0] * b[1], 0};
            width = size;
            break;
        default:
            out[0] = a[0] * b[1] - a[1] * b[0];
            break;
    }
    put(target(instruction), width, out);
    return true;
}

// vcmp, vmin, vmax, vscmp, vsge, vslt
bool allegrex::vector_unit::compare(const std::uint32_t instruction) {
    const std::uint32_t kind = instruction >> 23 & 7;
    if (kind == 1 || kind == 4) {
        return false;
    }
    const int size = size_of(instruction);
    const auto count = static_cast<std::size_t>(size);
    const vector a = first_operand(instruction, size);
    const vector b = second_operand(instruction, size);
    if (kind == 0) {
        // one bit for each element, then any of them and all of them
        std::uint32_t bits = 0;
        for (std::size_t place = 0; place < count; place++) {
            bits |= static_cast<std::uint32_t>(holds(instruction & 15, a[place], b[place])) << place;
        }
        const std::uint32_t all = (1U << count) - 1;
        const std::uint32_t changed = all | 0x30;
        control[3] = (control[3] & ~changed) | bits | static_cast<std::uint32_t>(bits != 0) << 4 | static_cast<std::uint32_t>(bits == all) << 5;
        drop_prefixes();
        return true;
    }
    vector out{};
    for (std::size_t place = 0; place < count; place++) {
        switch (kind) {
            case 2: out[place] = std::fmin(a[place], b[place]); break;
            case 3: out[place] = std::fmax(a[place], b[place]); break;
            case 5: out[place] = sign_of(a[place] - b[place]); break;
            case 6: out[place] = static_cast<float>(a[place] >= b[place]); break;
            default: out[place] = static_cast<float>(a[place] < b[place]); break;
        }
    }
    put(target(instruction), size, out);
    return true;
}

// constants, conversions and functions of one vector
bool allegrex::vector_unit::convert(const std::uint32_t instruction) {
    const std::uint32_t group = instruction >> 21 & 31;
    const std::uint32_t detail = instruction >> 16 & 31;
    const int size = size_of(instruction);
    const auto count = static_cast<std::size_t>(size);
    if (group == 0) {
        return with_one_operand(instruction);
    }
    if (group == 2) {
        return across(instruction);
    }
    vector out{};
    if (group == 3) {
        // vcst
        using namespace std::numbers;
        constexpr std::array<double, 20> constants = {0, std::numeric_limits<float>::max(), sqrt2, sqrt2 / 2, 2 * inv_sqrtpi, 2 * inv_pi, inv_pi, pi / 4, pi / 2, pi, e, log2e, log10e, ln2, ln10, 2 * pi, pi / 6,
                                                      ln2 / ln10, ln10 / ln2, sqrt3 / 2};
        if (detail >= constants.size()) {
            return false;
        }
        out.fill(static_cast<float>(constants[detail]));
    }
    else if (group >= 16 && group <= 19) {
        // vf2in, vf2iz, vf2iu, vf2id
        const vector a = first_operand(instruction, size);
        for (std::size_t place = 0; place < count; place++) {
            const double value = std::ldexp(static_cast<double>(a[place]), static_cast<int>(detail));
            const double whole = group == 16 ? std::nearbyint(value) : group == 17 ? std::trunc(value) : group == 18 ? std::ceil(value) : std::floor(value);
            out[place] = std::bit_cast<float>(to_whole(whole));
        }
    }
    else if (group == 20) {
        // vi2f
        const vector a = first_operand(instruction, size);
        for (std::size_t place = 0; place < count; place++) {
            out[place] = static_cast<float>(std::ldexp(static_cast<double>(std::bit_cast<std::int32_t>(a[place])), -static_cast<int>(detail)));
        }
    }
    else if (group == 21) {
        // vcmovt and vcmovf by one bit of the condition, 6 takes the bit of each element
        const std::uint32_t bit = detail & 7;
        const bool wanted = (detail & 8) == 0;
        const vector a = first_operand(instruction, size);
        out = get(target(instruction), size);
        for (std::uint32_t place = 0; place < count; place++) {
            if (get_condition(bit == 6 ? place : bit) == wanted) {
                out[place] = a[place];
            }
        }
    }
    else {
        return false;
    }
    put(target(instruction), size, out);
    return true;
}

bool allegrex::vector_unit::with_one_operand(const std::uint32_t instruction) {
    const std::uint32_t kind = instruction >> 16 & 31;
    const int size = size_of(instruction);
    const auto count = static_cast<std::size_t>(size);
    vector out{};
    if (kind == 3) {
        // vidt: a column of the unit matrix
        out[target(instruction) & (size == 4 ? 3 : 1)] = 1;
        put(target(instruction), size, out);
        return true;
    }
    if (kind == 6 || kind == 7) {
        // vzero, vone
        out.fill(kind == 7 ? 1.0F : 0.0F);
        put(target(instruction), size, out);
        return true;
    }
    const vector a = first_operand(instruction, size);
    for (std::size_t place = 0; place < count; place++) {
        const float value = a[place];
        switch (kind) {
            case 0: out[place] = value; break;
            case 1: out[place] = std::fabs(value); break;
            case 2: out[place] = -value; break;
            case 4: out[place] = clamped(value, 0); break;
            case 5: out[place] = clamped(value, -1); break;
            case 16: out[place] = 1 / value; break;
            case 17: out[place] = 1 / std::sqrt(value); break;
            case 18: out[place] = sine_of(value); break;
            case 19: out[place] = cosine_of(value); break;
            case 22: out[place] = std::sqrt(std::fabs(value)); break;
            case 23: out[place] = static_cast<float>(arcsine(value)); break;
            case 24: out[place] = -1 / value; break;
            case 26: out[place] = -sine_of(value); break;
            default: return false;
        }
    }
    put(target(instruction), size, out);
    return true;
}

// vfad, vavg, vocp, vsocp, vsgn and the control registers
bool allegrex::vector_unit::across(const std::uint32_t instruction) {
    const std::uint32_t kind = instruction >> 16 & 31;
    const int size = size_of(instruction);
    const auto count = static_cast<std::size_t>(size);
    if (kind == 16) {
        element(target(instruction)) = std::bit_cast<float>(control[instruction >> 8 & 15]);
        drop_prefixes();
        return true;
    }
    if (kind == 17) {
        control[instruction & 15] = std::bit_cast<std::uint32_t>(element(first(instruction)));
        return true;
    }
    if (kind != 4 && kind != 5 && kind != 6 && kind != 7 && kind != 10) {
        return false;
    }
    const vector a = first_operand(instruction, size);
    vector out{};
    int width = size;
    if (kind == 6 || kind == 7) {
        for (std::size_t place = 0; place < count; place++) {
            out[0] += a[place];
        }
        out[0] = kind == 7 ? out[0] / static_cast<float>(size) : out[0];
        width = 1;
    }
    else if (kind == 5) {
        if (size > 2) {
            return false;
        }
        for (std::size_t place = 0; place < count; place++) {
            out[2 * place] = clamped(1 - a[place], 0);
            out[2 * place + 1] = clamped(a[place], 0);
        }
        width = 2 * size;
    }
    else {
        for (std::size_t place = 0; place < count; place++) {
            out[place] = kind == 4 ? 1 - a[place] : sign_of(a[place]);
        }
    }
    put(target(instruction), width, out);
    return true;
}

// vmmul, vtfm, vhtfm, vmscl, vcrsp, vqmul, vmmov, vmidt, vmzero, vmone, vrot
bool allegrex::vector_unit::with_matrices(const std::uint32_t instruction) {
    const std::uint32_t kind = instruction >> 23 & 7;
    const int size = size_of(instruction);
    const auto count = static_cast<std::size_t>(size);
    if (kind == 0) {
        // the numbers of the first matrix are written turned around
        const matrix a = get_matrix(first(instruction), size);
        const matrix b = get_matrix(second(instruction), size);
        matrix out{};
        for (std::size_t line = 0; line < count; line++) {
            for (std::size_t place = 0; place < count; place++) {
                for (std::size_t inside = 0; inside < count; inside++) {
                    out[line][place] += a[place][inside] * b[line][inside];
                }
            }
        }
        put_matrix(target(instruction), size, out);
        return true;
    }
    if (kind <= 3) {
        // the size of the matrix is in the kind, a vector one shorter goes on with a 1
        const int width = static_cast<int>(kind) + 1;
        const auto places_of_it = static_cast<std::size_t>(width);
        const matrix a = get_matrix(first(instruction), width);
        vector b = get(second(instruction), width);
        for (std::size_t place = std::min(count, places_of_it); place < places_of_it; place++) {
            b[place] = place + 1 == places_of_it ? 1.0F : 0.0F;
        }
        vector out{};
        for (std::size_t place = 0; place < places_of_it; place++) {
            for (std::size_t inside = 0; inside < places_of_it; inside++) {
                out[place] += a[place][inside] * b[inside];
            }
        }
        put(target(instruction), width, out);
        return true;
    }
    if (kind == 4) {
        matrix out = get_matrix(first(instruction), size);
        const float by = element(second(instruction));
        for (vector& line : out) {
            for (float& one : line) {
                one *= by;
            }
        }
        put_matrix(target(instruction), size, out);
        return true;
    }
    if (kind == 5 && size >= 3) {
        const vector a = get(first(instruction), size);
        const vector b = get(second(instruction), size);
        const vector cross = {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0], 0};
        const vector product = {a[0] * b[3] + a[1] * b[2] - a[2] * b[1] + a[3] * b[0], -a[0] * b[2] + a[1] * b[3] + a[2] * b[0] + a[3] * b[1], a[0] * b[1] - a[1] * b[0] + a[2] * b[3] + a[3] * b[2],
                                -a[0] * b[0] - a[1] * b[1] - a[2] * b[2] + a[3] * b[3]};
        put(target(instruction), size, size == 3 ? cross : product);
        return true;
    }
    const std::uint32_t group = instruction >> 21 & 3;
    if (kind == 7 && group == 1) {
        const std::uint32_t detail = instruction >> 16 & 31;
        const float angle = element(first(instruction));
        const float sine = (detail & 16) != 0 ? -sine_of(angle) : sine_of(angle);
        const std::uint32_t sine_place = detail >> 2 & 3;
        const std::uint32_t cosine_place = detail & 3;
        vector out{};
        if (sine_place == cosine_place) {
            out.fill(sine);
        }
        out[sine_place] = sine;
        out[cosine_place] = cosine_of(angle);
        put(target(instruction), size, out);
        return true;
    }
    if (kind == 7 && group == 0) {
        const std::uint32_t detail = instruction >> 16 & 15;
        matrix out{};
        if (detail == 0) {
            out = get_matrix(first(instruction), size);
        }
        else if (detail == 3) {
            for (std::size_t place = 0; place < count; place++) {
                out[place][place] = 1;
            }
        }
        else if (detail == 7) {
            out.fill({1, 1, 1, 1});
        }
        else if (detail != 6) {
            return false;
        }
        put_matrix(target(instruction), size, out);
        return true;
    }
    return false;
}

// vpfxs, vpfxt, vpfxd, viim, vfim
bool allegrex::vector_unit::prefix(const std::uint32_t instruction) {
    const std::uint32_t kind = instruction >> 24 & 3;
    if (kind < 3) {
        control[kind] = instruction & 0xFFFFF;
        return true;
    }
    const std::uint32_t value = instruction & 0xFFFF;
    const bool half = (instruction >> 23 & 1) != 0;
    put(second(instruction), 1, {half ? from_half(value) : static_cast<float>(static_cast<std::int16_t>(value))});
    return true;
}
