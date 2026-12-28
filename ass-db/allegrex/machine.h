//
// The console's processor (Allegrex) and its memory, enough to run single functions of the game.
//

#ifndef MHFU_ASS_DB_MACHINE_H
#define MHFU_ASS_DB_MACHINE_H

#include <array>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <initializer_list>
#include <memory>
#include <string_view>
#include <type_traits>
#include <unordered_map>
#include <vector>

#include "vector_unit.h"

namespace allegrex {
    // Everything that goes wrong inside, an unknown instruction or an address outside the memory, is a std::runtime_error with the place in the code.
    class machine {
    public:
        using hook_function = std::function<void(machine&)>;

        machine();

        void load(std::uint32_t address, std::string_view bytes);

        template <class T>
            requires std::is_arithmetic_v<T>
        [[nodiscard]] T read(const std::uint32_t address) const {
            T value{};
            const std::uint32_t offset = offset_of(address);
            if (is_inside(offset, sizeof(T))) [[likely]] {
                std::memcpy(&value, memory.get() + offset, sizeof(T));
            }
            else {
                check_empty(address, sizeof(T));
            }
            return value;
        }

        template <class T>
            requires std::is_arithmetic_v<T>
        void write(const std::uint32_t address, const T value) {
            const std::uint32_t offset = offset_of(address);
            if (!is_inside(offset, sizeof(T))) [[unlikely]] {
                check_empty(address, sizeof(T));
                return;
            }
            std::memcpy(memory.get() + offset, &value, sizeof(T));
            if (decoded[offset / page_size]) [[unlikely]] {
                forget(offset, sizeof(T));
            }
        }

        // The addresses below the length hold nothing: reads give 0 and writes are lost. Without it they are an error like all outside the memory.
        void set_empty(const std::uint32_t length) { empty = length; }

        // a general register
        [[nodiscard]] std::uint32_t& reg(const int number) { return registers.at(static_cast<std::size_t>(number)); }

        // Work instead of the function at the address: it finds the arguments in the registers from 4 on and leaves the result in 2.
        void hook(std::uint32_t address, hook_function work);
        // the function of the game runs again while its hook is off
        void set_hook(std::uint32_t address, bool on);

        // Runs a function to its end and gives its result, a hook may do it too. Throws when it takes more steps than the most.
        std::uint32_t call(std::uint32_t address, std::initializer_list<std::uint32_t> arguments, std::uint64_t most_steps);

    private:
        enum class operation : std::uint8_t;

        struct instruction {
            operation kind;
            std::uint8_t s;
            std::uint8_t t;
            std::uint8_t d;
            std::uint8_t shift;
            std::uint32_t value; // the constant, or the whole word where the fields do not suffice
            std::uint32_t address;
        };

        struct switchable_hook {
            hook_function work;
            bool on;
        };

        struct releaser {
            void operator()(std::uint8_t* const bytes) const { std::free(bytes); }
        };

        static constexpr std::uint32_t memory_start = 0x08000000;
        static constexpr std::uint32_t memory_size = 0x04000000;
        static constexpr std::uint32_t page_size = 0x1000;
        // the last one leads to the next page
        using page = std::array<instruction, page_size / 4 + 1>;

        // the same memory without the cache starts at 0x40000000
        [[nodiscard]] static std::uint32_t offset_of(const std::uint32_t address) { return (address & 0x3FFFFFFF) - memory_start; }
        [[nodiscard]] static bool is_inside(const std::uint32_t offset, const std::uint32_t length) { return offset <= memory_size - length; }

        // apart from the code that runs all the time, which has to stay short
        [[noreturn, gnu::cold]] void fail_outside(std::uint32_t address) const;
        [[noreturn, gnu::cold]] void fail_unknown(std::uint32_t word) const;
        [[noreturn, gnu::cold]] void fail_endless() const;
        [[noreturn, gnu::cold]] void fail_two_jumps(std::uint32_t from) const;
        [[gnu::noinline]] void check_empty(std::uint32_t address, std::uint32_t length) const;
        // of something that has to be inside
        [[nodiscard]] std::uint32_t checked_offset(std::uint32_t address, std::uint32_t length) const;

        [[gnu::noinline]] void forget(std::uint32_t offset, std::uint32_t length);
        [[nodiscard]] instruction* fetch(std::uint32_t address);
        [[gnu::noinline]] page& make_page(std::uint32_t offset);
        [[gnu::noinline]] void decode_at(instruction& there) const;
        [[nodiscard]] static operation operation_of(std::uint32_t word);
        [[nodiscard]] static operation special_operation_of(std::uint32_t word);
        [[nodiscard]] static operation float_operation_of(std::uint32_t word);
        [[nodiscard]] static instruction decode(std::uint32_t word, std::uint32_t address);

        void run(std::uint64_t most_steps);
        struct branch {
            bool taken;
            bool likely; // the next instruction runs only when the branch is taken
            std::uint32_t to;
        };
        [[nodiscard]] branch decide(const instruction& now);
        [[gnu::always_inline]] inline void execute(const instruction& now);
        [[gnu::noinline]] void execute_rare(const instruction& now);
        [[gnu::noinline]] void execute_float(const instruction& now);
        [[gnu::noinline]] void move_part_of_quad(const instruction& now, bool to_memory);

        std::unique_ptr<std::uint8_t, releaser> memory;
        std::vector<std::unique_ptr<page>> decoded;
        std::unordered_map<std::uint32_t, switchable_hook> hooks;

        std::array<std::uint32_t, 32> registers{};
        std::array<float, 32> floats{};
        vector_unit vectors;
        std::uint32_t high = 0;
        std::uint32_t low = 0;
        std::uint32_t float_control = 0;
        bool float_condition = false;
        std::uint32_t place = 0;
        std::uint32_t empty = 0;
    };
} // allegrex

#endif //MHFU_ASS_DB_MACHINE_H
