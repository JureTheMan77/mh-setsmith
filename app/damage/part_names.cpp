#include "part_names.h"

#include <map>

namespace user_data {
    std::vector<std::string> part_names_of(const int monster_id) {
        using names = std::vector<std::string>;
        static const names wyvern{"Head", "Neck", "Back", "Belly", "Tail", "Wings", "Legs"};
        static const names finned{"Head", "Neck", "Back and tail fin", "Belly", "Tail", "Fins", "Legs"};
        static const names soft_wyvern{"Head", "Neck", "Body", "", "Tail", "Wings", "Legs"}; // Khezu and Gypceros
        static const names fatalis{"Head", "Neck", "Back and tail", "Belly", "", "Wings", "Legs"};
        static const names lao_shan{"Head", "Neck", "", "Back", "Tail", "Belly", "Feet"};
        static const names crab{"Head", "Body", "Shell", "Legs", "Claws", "Arms"};
        static const names ape{"Head", "Front legs", "Hind legs", "Body", "Tail"};
        static const names elder{"Head", "Neck", "Back", "Tail", "Front legs", "Hind legs", "Wings"};
        static const names clawed{"Head", "Neck", "Belly", "Back", "Tail", "Front legs", "Hind legs"}; // Tigrex and Akantor
        // by the numbers the game has for its monsters
        static const std::map<int, names> all{
            {1, wyvern}, {6, wyvern}, {11, wyvern}, {14, wyvern}, {17, wyvern}, {22, wyvern}, {26, wyvern}, {37, wyvern}, {38, wyvern}, {40, wyvern},
            {41, wyvern}, {42, wyvern}, {43, wyvern}, {44, wyvern}, {47, wyvern}, {49, wyvern}, {78, wyvern}, {82, wyvern},
            {8, finned}, {21, finned}, {46, finned}, {83, finned},
            {15, soft_wyvern}, {45, soft_wyvern}, {20, soft_wyvern}, {39, soft_wyvern},
            {2, fatalis}, {36, fatalis}, {71, fatalis},
            {7, lao_shan}, {50, lao_shan},
            {48, crab}, {86, crab}, {67, crab}, {87, crab}, {55, crab},
            {51, ape}, {52, ape}, {53, ape}, {84, ape}, {85, ape},
            {54, elder}, {60, elder}, {64, elder}, {65, elder},
            {75, clawed}, {76, clawed},
            {33, {"Head", "Body", "Horn"}},
            {58, {"", "", "", "Body", "", "Front tentacles", "Side tentacles"}},
            {59, {"Head", "Neck", "Back", "Front legs", "Hind legs", "Wings", "Tail"}},
            {81, {"Head", "Back", "Belly", "Blades", "Tail", "Front legs", "Hind legs"}},
            {88, {"Head", "Back", "Belly", "Front legs", "Hind legs", "", "Tail"}},
        };
        const auto found = all.find(monster_id);
        return found != all.end() ? found->second : names();
    }
} // user_data
