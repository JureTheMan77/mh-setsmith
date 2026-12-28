//
// The interpreter of the console's processor on short programs written here word by word.
//

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <format>
#include <functional>
#include <initializer_list>
#include <iostream>
#include <numbers>
#include <stdexcept>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "allegrex/exact_math.h"
#include "allegrex/machine.h"

namespace {
    using allegrex::machine;
    using word = std::uint32_t;

    int checks = 0;
    int failures = 0;

    void check(const bool ok, const std::string& what) {
        checks++;
        if (!ok) {
            failures++;
            std::cout << "FAIL " << what << "\n";
        }
    }

    template <class T>
    void same(const T& found, const T& wanted, const std::string& what) {
        check(found == wanted, std::format("{}: {} instead of {}", what, found, wanted));
    }

    constexpr word code = 0x08804000;
    constexpr word data = 0x09000000;
    constexpr word stack = 0x0BF00000;
    constexpr word back = 0x03E00008; // jr $ra
    constexpr word nop = 0;
    constexpr std::uint64_t plenty = 10000;

    // registers by their numbers
    constexpr word v0 = 2;
    constexpr word a0 = 4;
    constexpr word a1 = 5;
    constexpr word t0 = 8;

    constexpr word immediate(const word op, const word s, const word t, const word value) {
        return op << 26 | s << 21 | t << 16 | (value & 0xFFFF);
    }

    constexpr word special(const word s, const word t, const word d, const word shift, const word function) {
        return s << 21 | t << 16 | d << 11 | shift << 6 | function;
    }

    std::string bytes_of(const std::vector<word>& words) {
        std::string out;
        for (const word one : words) {
            for (int shift = 0; shift < 32; shift += 8) {
                out.push_back(static_cast<char>(one >> shift & 0xFF));
            }
        }
        return out;
    }

    // the program goes back by itself
    machine loaded(std::vector<word> program) {
        machine out;
        program.insert(program.end(), {back, nop});
        out.load(code, bytes_of(program));
        out.reg(29) = stack;
        return out;
    }

    word run(const std::vector<word>& program, const std::initializer_list<word> arguments) {
        machine one = loaded(program);
        return one.call(code, arguments, plenty);
    }

    std::string error_of(const std::function<void()>& work) {
        try {
            work();
        }
        catch (const std::runtime_error& error) {
            return error.what();
        }
        return "";
    }

    void whole_numbers() {
        same(run({special(a0, a1, v0, 0, 33)}, {7, 0xFFFFFFFE}), 5u, "addu wraps");
        same(run({special(a0, a1, v0, 0, 42)}, {0xFFFFFFFF, 1}), 1u, "slt has a sign");
        same(run({special(a0, a1, v0, 0, 43)}, {0xFFFFFFFF, 1}), 0u, "sltu has none");
        same(run({immediate(9, a0, v0, 0xFFFF)}, {5}), 4u, "addiu extends its sign");
        same(run({immediate(12, a0, v0, 0xFFFF)}, {0x12345678}), 0x5678u, "andi does not");
        same(run({special(0, a0, v0, 4, 3)}, {0x80000000}), 0xF8000000u, "sra");
        same(run({special(1, a0, v0, 8, 2)}, {0x12345678}), 0x78123456u, "rotr");
        // the lower half of what is added to hi and lo
        same(run({special(a0, 0, 0, 0, 19), special(0, 0, 0, 0, 17), special(a0, a1, 0, 0, 28), special(0, 0, v0, 0, 18)}, {3, 5}), 18u, "madd");
        same(run({special(a0, a1, 0, 0, 26), special(0, 0, v0, 0, 16)}, {0xFFFFFFF9, 2}), 0xFFFFFFFFu, "div leaves the rest in hi");
        same(run({special(a0, a1, v0, 0, 44)}, {0xFFFFFFFF, 2}), 2u, "max");
        same(run({special(a0, 0, v0, 0, 22)}, {0x00010000}), 15u, "clz");
        same(run({31u << 26 | a0 << 21 | v0 << 16 | 7 << 11 | 4 << 6}, {0xABCDE}), 0xCDu, "ext takes eight bits from the fourth");
        same(run({special(a1, 0, v0, 0, 33), 31u << 26 | a0 << 21 | v0 << 16 | 11 << 11 | 4 << 6 | 4}, {0xCD, 0xFFFFFFFF}), 0xFFFFFCDFu, "ins puts eight bits at the fourth");
        same(run({31u << 26 | a0 << 16 | v0 << 11 | 16 << 6 | 32}, {0x80}), 0xFFFFFF80u, "seb");
        // the register that is always 0
        same(run({immediate(9, 0, 0, 5), special(0, 0, v0, 0, 33)}, {}), 0u, "nothing stays in $zero");
    }

    void branches() {
        // v0 = 1, over the next two but for the slot
        same(run({immediate(9, 0, v0, 1), immediate(4, 0, 0, 2), immediate(9, v0, v0, 10), immediate(9, v0, v0, 100)}, {}), 11u, "the slot of a taken branch runs");
        same(run({immediate(9, 0, v0, 1), immediate(5, 0, 0, 2), immediate(9, v0, v0, 10), immediate(9, v0, v0, 100)}, {}), 111u, "a branch not taken goes on");
        same(run({immediate(9, 0, v0, 1), immediate(20, a0, 0, 2), immediate(9, v0, v0, 10), immediate(9, v0, v0, 100)}, {1}), 101u, "a likely branch not taken skips its slot");
        same(run({immediate(9, 0, v0, 1), immediate(20, a0, 0, 2), immediate(9, v0, v0, 10), immediate(9, v0, v0, 100)}, {0}), 11u, "a likely branch taken runs it");
        // the slot changes the register after the branch has read it
        same(run({immediate(9, 0, v0, 0), immediate(4, a0, 0, 2), immediate(9, 0, a0, 9), immediate(9, 0, v0, 7)}, {0}), 0u, "a branch reads its registers before the slot");
        // 5 + 4 + 3 + 2 + 1
        same(run({special(0, 0, v0, 0, 33), special(v0, a0, v0, 0, 33), immediate(9, a0, a0, 0xFFFF), immediate(7, a0, 0, 0xFFFD), nop}, {5}), 15u, "a loop");
        // the same from every place around the end of a page of decoded code: a loop, a branch over its slot and one into it
        const std::vector<word> program = {immediate(9, 0, v0, 0), special(v0, a0, v0, 0, 33), immediate(9, a0, a0, 0xFFFF), immediate(7, a0, 0, 0xFFFD), immediate(9, v0, v0, 100), immediate(20, v0, 0, 2), immediate(9, v0, v0, 1000), immediate(20, 0, 0, 1), immediate(9, v0, v0, 1),
                                           back, nop};
        for (word start = code + 0x1000 - 48; start <= code + 0x1000; start += 4) {
            machine around;
            around.load(start, bytes_of(program));
            around.reg(29) = stack;
            same(around.call(start, {5}, plenty), 516u, std::format("a loop at {:#x}", start));
        }
        // what every kind of branch makes of -1, 0 and 1, 1 when it is taken
        const auto taken = [](const word branch, const word value) { return run({immediate(9, 0, v0, 1), branch | 2, nop, immediate(9, 0, v0, 0)}, {value}); };
        const std::vector<std::tuple<std::string, word, std::array<word, 3>>> kinds = {{"blez", immediate(6, a0, 0, 0), {1, 1, 0}}, {"bgtz", immediate(7, a0, 0, 0), {0, 0, 1}}, {"blezl", immediate(22, a0, 0, 0), {1, 1, 0}},
                                                                                       {"bgtzl", immediate(23, a0, 0, 0), {0, 0, 1}}, {"bltz", immediate(1, a0, 0, 0), {1, 0, 0}}, {"bgez", immediate(1, a0, 1, 0), {0, 1, 1}},
                                                                                       {"bnel", immediate(21, a0, 0, 0), {1, 0, 1}}, {"bne", immediate(5, a0, 0, 0), {1, 0, 1}}, {"beq", immediate(4, a0, 0, 0), {0, 1, 0}}};
        for (const auto& [name, branch, wanted] : kinds) {
            for (std::size_t place = 0; place < wanted.size(); place++) {
                same(taken(branch, static_cast<word>(place) - 1), wanted.at(place), std::format("{} of {}", name, static_cast<int>(place) - 1));
            }
        }
        same(run({immediate(9, 0, v0, 7), special(a0, a1, v0, 0, 10)}, {3, 0}), 3u, "movz of 0");
        same(run({immediate(9, 0, v0, 7), special(a0, a1, v0, 0, 10)}, {3, 1}), 7u, "movz of 1");
        same(run({immediate(9, 0, v0, 7), special(a0, a1, v0, 0, 11)}, {3, 0}), 7u, "movn of 0");
        same(run({immediate(9, 0, v0, 7), special(a0, a1, v0, 0, 11)}, {3, 1}), 3u, "movn of 1");
        // jalr puts the way back into the register it names
        same(run({special(a0, 0, t0, 0, 9), immediate(9, 0, v0, 1), special(0, 0, 0, 0, 0)}, {code + 12}), 1u, "jalr runs its slot");
    }

    void memory() {
        machine one = loaded({immediate(34, a0, v0, 4), immediate(38, a0, v0, 1)}); // lwl, lwr
        one.write<word>(data, 0x44332211);
        one.write<word>(data + 4, 0x88776655);
        same(one.call(code, {data}, plenty), 0x55443322u, "lwl and lwr read a word from any place");
        machine two = loaded({immediate(42, a0, a1, 4), immediate(46, a0, a1, 1)}); // swl, swr
        two.write<word>(data, 0x44332211);
        two.write<word>(data + 4, 0x88776655);
        (void)two.call(code, {data, 0xAABBCCDD}, plenty);
        same(two.read<word>(data), 0xBBCCDD11u, "swr");
        same(two.read<word>(data + 4), 0x887766AAu, "swl");
        machine three = loaded({immediate(32, a0, v0, 1)});
        three.write<word>(data, 0x0000F000);
        same(three.call(code, {data}, plenty), 0xFFFFFFF0u, "lb extends the sign");
        // the same place without the cache
        same(three.call(code, {data | 0x40000000}, plenty), 0xFFFFFFF0u, "an address of the uncached memory");
    }

    float with_floats(const word instruction, const float first, const float second, const word mode = 0) {
        // mtc1 a0 to f1, a1 to f2, ctc1 mode, the instruction into f0, mfc1
        machine one = loaded({17u << 26 | 4 << 21 | a0 << 16 | 1 << 11, 17u << 26 | 4 << 21 | a1 << 16 | 2 << 11, 17u << 26 | 6 << 21 | 6 << 16 | 31 << 11, instruction, 17u << 26 | v0 << 16});
        return std::bit_cast<float>(one.call(code, {std::bit_cast<word>(first), std::bit_cast<word>(second), mode}, plenty));
    }

    constexpr word float_op(const word function) {
        return 17u << 26 | 16 << 21 | 2 << 16 | 1 << 11 | function;
    }

    void floats() {
        same(with_floats(float_op(0), 1.5F, 2.25F), 3.75F, "add.s");
        same(with_floats(float_op(3), 1, 4), 0.25F, "div.s");
        same(with_floats(float_op(4), 9, 0), 3.0F, "sqrt.s");
        const std::array<std::array<int, 2>, 4> wanted = {{{2, -2}, {2, -2}, {3, -2}, {2, -3}}};
        for (word mode = 0; mode < 4; mode++) {
            same(std::bit_cast<int>(with_floats(float_op(36), 2.5F, 0, mode)), wanted.at(mode)[0], std::format("cvt.w.s of 2.5 in mode {}", mode));
            same(std::bit_cast<int>(with_floats(float_op(36), -2.5F, 0, mode)), wanted.at(mode)[1], std::format("cvt.w.s of -2.5 in mode {}", mode));
        }
        // c.lt.s and bc1t over v0 = 1
        const std::vector<word> less = {17u << 26 | 4 << 21 | a0 << 16 | 1 << 11, 17u << 26 | 4 << 21 | a1 << 16 | 2 << 11, 17u << 26 | 16 << 21 | 2 << 16 | 1 << 11 | 60, immediate(9, 0, v0, 5), 17u << 26 | 8 << 21 | 1 << 16 | 2, nop, immediate(9, 0, v0, 1)};
        same(run(less, {std::bit_cast<word>(1.0F), std::bit_cast<word>(2.0F)}), 5u, "bc1t after a true c.lt.s");
        same(run(less, {std::bit_cast<word>(2.0F), std::bit_cast<word>(1.0F)}), 1u, "bc1t after a false one");
    }

    // vectors of four go through the memory: lv.q from a0 and a0 + 16 to C000 and C010, the program, sv.q of C020 to a1
    constexpr word load_quad(const word target, const word offset) {
        return 54u << 26 | a0 << 21 | (target & 31) << 16 | offset | target >> 5;
    }

    std::array<float, 4> with_vectors(const std::vector<word>& program, const std::array<float, 4>& first, const std::array<float, 4>& second) {
        std::vector<word> all = {load_quad(0, 0), load_quad(1, 16)};
        all.insert(all.end(), program.begin(), program.end());
        all.push_back(62u << 26 | a1 << 21 | 2 << 16);
        machine one = loaded(all);
        for (word place = 0; place < 4; place++) {
            one.write<float>(data + 4 * place, first.at(place));
            one.write<float>(data + 16 + 4 * place, second.at(place));
        }
        (void)one.call(code, {data, data + 0x100}, plenty);
        std::array<float, 4> out{};
        for (word place = 0; place < 4; place++) {
            out.at(place) = one.read<float>(data + 0x100 + 4 * place);
        }
        return out;
    }

    constexpr word quad = 1 << 15 | 1 << 7;
    constexpr word triple = 1 << 15;

    void vectors() {
        constexpr std::array<float, 4> first = {1, 2, 3, 4};
        constexpr std::array<float, 4> second = {10, 20, 30, 40};
        using four = std::array<float, 4>;
        check(with_vectors({24u << 26 | 1 << 16 | 0 << 8 | quad | 2}, first, second) == four{11, 22, 33, 44}, "vadd.q");
        check(with_vectors({25u << 26 | 1 << 23 | 1 << 16 | triple | 2}, first, second)[0] == 140, "vdot.t adds three products");
        // vpfxs: y, -x, |z|, 1
        const word prefix = 55u << 26 | (1 | 0 << 2 | 2 << 4 | 1 << 6) | 1 << 10 | 1 << 15 | 1 << 17;
        check(with_vectors({prefix, 24u << 26 | 1 << 16 | quad | 2}, {1, 2, -3, 4}, second) == four{12, 19, 33, 41}, "vpfxs swaps, negates and puts constants in");
        check(with_vectors({prefix, 24u << 26 | 1 << 16 | quad | 2, 24u << 26 | 1 << 16 | quad | 2}, first, second) == four{11, 22, 33, 44}, "a prefix holds for one instruction");
        // vrot.t with [0, s, c]: a quarter turn has only the sine, two of them only the cosine
        const word turn = 60u << 26 | 7 << 23 | 1 << 21 | 6 << 16 | 0 << 8 | triple | 2;
        for (const auto& [angle, sine, cosine] : {std::array<float, 3>{1, 1, 0}, std::array<float, 3>{2, 0, -1}}) {
            const auto turned = with_vectors({turn}, {angle, 0, 0, 0}, second);
            check(turned[0] == 0 && turned[1] == sine && turned[2] == cosine, std::format("vrot.t of {} quarter turns: {} {} {}", angle, turned[0], turned[1], turned[2]));
        }
        check(with_vectors({turn | 16 << 16}, {1, 0, 0, 0}, second)[1] == -1, "vrot.t with a negative sine");
        // vcmp.q LT and vcmovt.q by all of it, into C020 that holds C010
        const word copy = 52u << 26 | 1 << 8 | quad | 2;
        const word compare = 27u << 26 | 1 << 16 | quad | 2;
        const word move = 52u << 26 | 21 << 21 | 6 << 16 | 0 << 8 | quad | 2;
        check(with_vectors({copy, compare, move}, {1, 50, 3, 60}, second) == four{1, 20, 3, 40}, "vcmp and vcmovt choose by element");
        const auto move_by = [](const word bit) { return (52u << 26 | 21 << 21 | 0 << 8 | quad | 2) | bit << 16; };
        check(with_vectors({copy, compare, move_by(4)}, {1, 50, 3, 60}, second) == four{1, 50, 3, 60}, "bit 4 is any of them");
        check(with_vectors({copy, compare, move_by(5)}, {1, 50, 3, 60}, second) == second, "bit 5 is all of them");
        check(with_vectors({copy, compare, move_by(5)}, first, second) == first, "bit 5 when all are");
        check(with_vectors({copy, compare, move_by(5 | 8)}, {1, 50, 3, 60}, second) == four{1, 50, 3, 60}, "vcmovf");
        // vpfxd: to 0..1, to -1..1, as it is, not at all
        check(with_vectors({copy, 55u << 26 | 2 << 24 | 1 | 3 << 2 | 1 << 11, 52u << 26 | quad | 2}, {-5, -5, -5, -5}, second) == four{0, -1, -5, 40}, "vpfxd cuts and keeps");
        check(with_vectors({55u << 26 | 2 << 24 | 1 | 3 << 2, 52u << 26 | quad | 2}, {5, 5, 5, 5}, second) == four{1, 1, 5, 5}, "vpfxd cuts above");
        // the columns of M000 are the two vectors and zeros
        check(with_vectors({60u << 26 | 3 << 23 | quad | 2}, first, second) == four{30, 300, 0, 0}, "vtfm4.q");
        check(with_vectors({60u << 26 | 3 << 23 | triple | 2}, first, second) == four{18, 180, 0, 0}, "vhtfm4.t takes 1 for the last");
        check(with_vectors({60u << 26 | 7 << 23 | 3 << 16 | quad | 4, 60u << 26 | 3 << 23 | 4 << 8 | quad | 2}, first, second) == first, "vmidt.q");
        // vfim and viim to S020 and S021
        const auto constants = with_vectors({copy, 55u << 26 | 3 << 24 | 1 << 23 | 2 << 16 | 0x3E00, 55u << 26 | 3 << 24 | 0x22 << 16 | 0xFFFB}, first, second);
        check(constants == four{1.5F, -5, 30, 40}, "vfim and viim");
        check(with_vectors({25u << 26 | 2 << 23 | 1 << 16 | quad | 2}, first, second) == four{10, 20, 30, 40}, "vscl.q");
        check(with_vectors({copy, 60u << 26 | 5 << 23 | 0x24 << 16 | 0 << 8 | triple | 2}, {0, 0, 0, 0}, second) == four{0, 0, 0, 40}, "vcrsp.t leaves the fourth");
        check(with_vectors({copy, 60u << 26 | 5 << 23 | 1 << 16 | triple | 2}, {1, 0, 0, 0}, {0, 1, 0, 9}) == four{0, 0, 1, 9}, "x cross y is z");
        check(with_vectors({60u << 26 | 5 << 23 | 1 << 16 | quad | 2}, {1, 0, 0, 0}, {0, 1, 0, 0}) == four{0, 0, 1, 0}, "i times j is k");
        // vf2iz with two bits after the point and vi2f back
        check(with_vectors({52u << 26 | 17 << 21 | 2 << 16 | quad | 2, 52u << 26 | 20 << 21 | 2 << 16 | 2 << 8 | quad | 2}, {1.3F, -1.3F, 2, 0.2F}, second) == four{1.25F, -1.25F, 2, 0}, "vf2iz and vi2f");
        // a quad from an address between two
        const auto part = [](const word op, const word base, const word target, const word offset, const bool right) { return op << 26 | base << 21 | target << 16 | offset | (right ? 2 : 0); };
        check(with_vectors({part(53, a0, 2, 16, false), part(53, a0, 2, 4, true)}, first, second) == four{2, 3, 4, 10}, "lvl.q and lvr.q");
        check(with_vectors({part(61, a0, 1, 16, false), part(61, a0, 1, 4, true), load_quad(2, 0)}, first, second) == four{1, 10, 20, 30}, "svr.q");
        check(with_vectors({part(61, a0, 1, 16, false), part(61, a0, 1, 4, true), load_quad(2, 16)}, first, second) == four{40, 20, 30, 40}, "svl.q");
    }

    // rows of M100 and M200 through lv.q, the product into M300
    std::array<std::array<float, 4>, 4> product(const word left, const word right) {
        std::vector<word> all;
        for (word column = 0; column < 4; column++) {
            all.push_back(load_quad(4 + column, 16 * column));
            all.push_back(load_quad(8 + column, 64 + 16 * column));
        }
        all.push_back(60u << 26 | right << 16 | left << 8 | quad | 12);
        for (word column = 0; column < 4; column++) {
            all.push_back(62u << 26 | a1 << 21 | (12 + column) << 16 | 16 * column);
        }
        machine one = loaded(all);
        for (word place = 0; place < 16; place++) {
            one.write<float>(data + 4 * place, static_cast<float>(place + 1));
            one.write<float>(data + 64 + 4 * place, static_cast<float>((place * 7 + 3) % 11));
        }
        (void)one.call(code, {data, data + 0x100}, plenty);
        std::array<std::array<float, 4>, 4> out{};
        for (word place = 0; place < 16; place++) {
            out.at(place / 4).at(place % 4) = one.read<float>(data + 0x100 + 4 * place);
        }
        return out;
    }

    void matrices() {
        std::array<std::array<double, 4>, 4> a{};
        std::array<std::array<double, 4>, 4> b{};
        for (std::size_t place = 0; place < 16; place++) {
            a.at(place / 4).at(place % 4) = static_cast<double>(place + 1);
            b.at(place / 4).at(place % 4) = static_cast<double>((place * 7 + 3) % 11);
        }
        // the processor turns the first matrix of vmmul around, so the assemblers write E of it
        for (const bool turned : {false, true}) {
            const auto found = product(turned ? 4 | 32 : 4, 8);
            bool ok = true;
            for (std::size_t column = 0; column < 4; column++) {
                for (std::size_t row = 0; row < 4; row++) {
                    double sum = 0;
                    for (std::size_t inside = 0; inside < 4; inside++) {
                        sum += (turned ? a.at(inside).at(row) : a.at(row).at(inside)) * b.at(column).at(inside);
                    }
                    ok &= found.at(column).at(row) == static_cast<float>(sum);
                }
            }
            check(ok, std::format("vmmul.q with the first matrix turned: {}", turned));
        }
    }

    void hooks() {
        machine one = loaded({immediate(9, 29, 29, 0xFFF0), immediate(43, 29, 31, 0), 3u << 26 | (code + 0x100) >> 2, immediate(9, 0, a0, 3), immediate(35, 29, 31, 0), immediate(9, 29, 29, 16), immediate(9, v0, v0, 1)});
        int calls = 0;
        one.hook(code + 0x100, [&](machine& inside) {
            calls++;
            inside.reg(v0) = inside.reg(a0) * 100;
        });
        same(one.call(code, {}, plenty), 301u, "a hook gets the arguments and gives the result");
        same(calls, 1, "it is called once");
        one.write<word>(code + 0x100, back);
        one.write<word>(code + 0x104, immediate(9, a0, v0, 5));
        same(one.call(code, {}, plenty), 301u, "a hook hides the code under it");
        one.set_hook(code + 0x100, false);
        same(one.call(code, {}, plenty), 9u, "without it the code runs");
        one.set_hook(code + 0x100, true);
        same(one.call(code, {}, plenty), 301u, "and it can come back");
        // a hook that calls the program itself
        machine two = loaded({special(a0, a0, v0, 0, 33)});
        two.hook(code + 0x200, [](machine& inside) { inside.reg(v0) = inside.call(code, {21}, plenty); });
        same(two.call(code + 0x200, {}, plenty), 42u, "a hook can call the game");
        same(two.reg(29), stack, "the stack stays where it was");
    }

    void changed_code() {
        machine one = loaded({immediate(9, 0, v0, 1)});
        same(one.call(code, {}, plenty), 1u, "before the change");
        one.write<word>(code, immediate(9, 0, v0, 2));
        same(one.call(code, {}, plenty), 2u, "a written instruction counts");
        one.load(code, bytes_of({immediate(9, 0, v0, 3)}));
        same(one.call(code, {}, plenty), 3u, "a loaded one too");
    }

    void errors() {
        check(error_of([] { (void)run({0xFFFFFFFF}, {}); }).contains("0x8804000"), "an unknown instruction says where it is");
        check(error_of([] { (void)run({nop, immediate(35, 0, v0, 0)}, {}); }).contains("0x8804004"), "a read outside the memory too");
        check(error_of([] { (void)run({immediate(43, a0, a0, 0)}, {0x0C000000}); }).contains("0xc000000"), "a write past the end says to where");
        check(!error_of([] { (void)run({immediate(4, 0, 0, 0xFFFF), nop}, {}); }).empty(), "a loop without an end is stopped");
        check(error_of([] { (void)run({special(t0, 0, 0, 0, 8), nop}, {}); }).contains("0x0"), "a jump to nowhere");
        // through a pointer to nothing
        machine empty = loaded({immediate(43, a0, a1, 0), immediate(35, a0, v0, 0)});
        empty.set_empty(0x1000);
        same(empty.call(code, {0xFFC, 7}, plenty), 0u, "nothing stays in the empty memory");
        check(!error_of([&] { (void)empty.call(code, {0xFFD, 7}, plenty); }).empty(), "past the empty memory");
        check(!error_of([&] { (void)empty.call(0x100, {}, plenty); }).empty(), "no code runs in the empty memory");
        check(error_of([] { (void)run({immediate(4, 0, 0, 2), immediate(4, 0, 0, 1), nop}, {}); }).contains("0x8804004"), "a branch in a slot");
        machine one = loaded({0xFFFFFFFF});
        check(!error_of([&] { (void)one.call(code, {}, plenty); }).empty() && one.reg(29) == stack, "an error leaves the stack as it was");
    }

    void exact_functions() {
        check(allegrex::sine(1) == 1 && allegrex::sine(2) == 0 && allegrex::sine(-1) == -1 && allegrex::cosine(0) == 1 && allegrex::cosine(1) == 0 && allegrex::cosine(2) == -1, "whole quarter turns are exact");
        double worst = 0;
        for (int step = -5000; step <= 5000; step++) {
            const double at = step * 0.00173;
            worst = std::max({worst, std::abs(allegrex::sine(at) - std::sin(at * std::numbers::pi / 2)), std::abs(allegrex::cosine(at) - std::cos(at * std::numbers::pi / 2))});
        }
        check(worst < 1e-12, std::format("the sine is {} off", worst));
        worst = 0;
        for (int step = -1000; step <= 1000; step++) {
            worst = std::max(worst, std::abs(allegrex::arcsine(step / 1000.0) - std::asin(step / 1000.0) * 2 / std::numbers::pi));
        }
        check(worst < 1e-12, std::format("the arcsine is {} off", worst));
    }
}

int main() {
    const std::vector<std::pair<std::string, std::function<void()>>> tests = {{"whole numbers", whole_numbers}, {"branches", branches}, {"memory", memory}, {"floats", floats}, {"vectors", vectors}, {"matrices", matrices},
                                                                              {"hooks", hooks}, {"changed code", changed_code}, {"errors", errors}, {"exact functions", exact_functions}};
    for (const auto& [name, test] : tests) {
        try {
            test();
        }
        catch (const std::exception& error) {
            check(false, name + " threw " + error.what());
        }
    }
    std::cout << checks - failures << "/" << checks << " checks passed\n";
    return failures == 0 ? 0 : 1;
}
