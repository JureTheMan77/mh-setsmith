#include "broken_part.h"

#include <format>
#include <map>
#include <stdexcept>

namespace {
    constexpr int kirin = 33;

    using breaks = std::map<int, int>; // number -> part

    const std::map<int, breaks>& all_breaks() {
        static const breaks head{{1, 0}};
        static const breaks head_and_wings{{1, 0}, {2, 5}};
        static const breaks fatalis{{0, 0}, {1, 0}, {2, 0}, {3, 5}, {4, 3}}; // an eye and two horns, wings, belly
        static const breaks lao_shan{{0, 0}, {1, 0}, {2, 2}, {3, 2}, {4, 2}};
        static const breaks back_fin{{1, 2}};
        static const breaks belly{{1, 3}};
        static const breaks garuga{{1, 0}, {2, 0}, {3, 2}, {4, 5}}; // beak, ear, mane, wings
        static const breaks hermitaur{{1, 2}, {2, 4}};
        static const breaks ceanataur{{1, 2}, {2, 2}, {3, 2}, {4, 4}}; // the shell by what it wears
        static const breaks ape{{1, 0}, {2, 4}};
        static const breaks congalala{{1, 0}, {2, 1}};
        static const breaks elder{{0, 0}, {1, 6}};
        static const std::map<int, breaks> all{
            {1, head_and_wings}, {11, head_and_wings}, {37, head_and_wings}, {41, head_and_wings}, {42, head_and_wings}, {49, head_and_wings},
            {2, fatalis}, {36, fatalis}, {71, fatalis},
            {6, head}, {38, head}, {14, head}, {43, head}, {26, head}, {44, head}, {15, head}, {45, head}, {20, head}, {39, head}, {82, head},
            {7, lao_shan}, {50, lao_shan},
            {8, back_fin}, {21, back_fin}, {46, back_fin},
            {17, belly}, {22, belly}, {47, belly},
            {40, garuga}, {78, garuga},
            {48, hermitaur}, {86, hermitaur},
            {67, ceanataur}, {87, ceanataur},
            {51, ape}, {53, ape}, {84, ape},
            {52, congalala}, {85, congalala},
            {54, elder}, {60, elder}, {64, elder}, {65, elder},
            {55, {{0, 2}, {1, 3}}},
            {58, {{0, 6}}},
            {59, {{0, 0}}},
            {75, {{1, 5}, {2, 0}}},
            {76, {{0, 5}, {1, 0}, {2, 2}, {3, 3}}},
            {81, {{1, 3}, {2, 0}, {3, 4}}},
            {83, {{1, 0}, {2, 2}}},
            {88, {{0, 3}, {1, 0}, {2, 2}, {3, 1}}},
        };
        return all;
    }
}

std::optional<int> game::broken_part(const int kind, const int number) {
    if (kind == kirin && number == 0) {
        return std::nullopt;
    }
    const auto of_kind = all_breaks().find(kind);
    if (of_kind == all_breaks().end() || !of_kind->second.contains(number)) {
        throw std::runtime_error(std::format("Break {} of monster {} is not one the game has", number, kind));
    }
    return of_kind->second.at(number);
}
