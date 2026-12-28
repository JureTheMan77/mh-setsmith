//
// The vector unit of the console's processor (VFPU): 128 floats that an instruction takes as columns, rows or matrices.
//

#ifndef MHFU_ASS_DB_VECTOR_UNIT_H
#define MHFU_ASS_DB_VECTOR_UNIT_H

#include <array>
#include <cstdint>

namespace allegrex {
    class vector_unit {
    public:
        // false for an instruction the unit does not know, nothing changes then
        [[nodiscard, gnu::noinline]] bool run(std::uint32_t instruction);

        // one element, or one of the four of a quad, by the register number of an instruction
        [[nodiscard]] float& element(std::uint32_t number);
        [[nodiscard]] float& of_quad(std::uint32_t number, int place);

        // as mfv and mtv see them: the elements below 128, the control registers above
        [[nodiscard]] std::uint32_t get_word(std::uint32_t number) const;
        void set_word(std::uint32_t number, std::uint32_t value);

        // a bit that vcmp left
        [[nodiscard]] bool get_condition(std::uint32_t number) const;

    private:
        using vector = std::array<float, 4>;
        using matrix = std::array<vector, 4>;

        // these run several times in every instruction
        [[nodiscard, gnu::always_inline]] inline vector get(std::uint32_t number, int size) const;
        [[nodiscard, gnu::always_inline]] inline vector first_operand(std::uint32_t instruction, int size) const;
        [[nodiscard, gnu::always_inline]] inline vector second_operand(std::uint32_t instruction, int size) const;
        [[nodiscard]] matrix get_matrix(std::uint32_t number, int size) const;
        // both use the prefixes up
        [[gnu::always_inline]] inline void put(std::uint32_t number, int size, const vector& value);
        [[gnu::noinline]] void put_with_prefix(std::uint32_t number, int size, const vector& value);
        void put_matrix(std::uint32_t number, int size, const matrix& value);
        void drop_prefixes();

        bool add(std::uint32_t instruction);
        bool multiply(std::uint32_t instruction);
        bool compare(std::uint32_t instruction);
        bool convert(std::uint32_t instruction);
        bool with_one_operand(std::uint32_t instruction);
        bool across(std::uint32_t instruction);
        bool with_matrices(std::uint32_t instruction);
        bool prefix(std::uint32_t instruction);

        static constexpr std::uint32_t no_prefix = 0xE4;

        std::array<float, 128> elements{};
        std::array<std::uint32_t, 16> control{no_prefix, no_prefix, 0, 0x3F};
    };
} // allegrex

#endif //MHFU_ASS_DB_VECTOR_UNIT_H
