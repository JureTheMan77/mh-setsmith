//
// Which tests a program runs: all, a part of them or those named, so that ctest -j can run the parts side by side.
//

#ifndef MHFU_APP_TESTS_TEST_CHOICE_H
#define MHFU_APP_TESTS_TEST_CHOICE_H

#include <cstdio>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace test_support {
    class test_choice {
    private:
        int part = 1;
        int parts = 1;
        std::set<std::string> names;
        int seen = 0;
        int taken = 0;

    public:
        test_choice() = default;

        // --part 2/4 takes every fourth test from the second on, other arguments are names of tests, nullopt for a part that is none
        [[nodiscard]] static std::optional<test_choice> from(const std::vector<std::string>& arguments) {
            test_choice out;
            if (arguments.empty() || arguments.front() != "--part") {
                out.names = {arguments.begin(), arguments.end()};
                return out;
            }
            char rest = 0;
            if (arguments.size() != 2 || std::sscanf(arguments.at(1).c_str(), "%2d/%2d%c", &out.part, &out.parts, &rest) != 2 || out.part < 1 || out.part > out.parts) {
                return std::nullopt;
            }
            return out;
        }

        [[nodiscard]] bool takes(const std::string& name) {
            const bool out = names.empty() ? seen++ % parts == part - 1 : names.contains(name);
            taken += out;
            return out;
        }

        // false when a name is no test or the part has none
        [[nodiscard]] bool is_complete() const {
            return names.empty() ? taken > 0 : taken == static_cast<int>(names.size());
        }
    };
} // test_support

#endif //MHFU_APP_TESTS_TEST_CHOICE_H
