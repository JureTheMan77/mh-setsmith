#include "body_part.h"

#include <map>

namespace user_data {
    std::vector<std::optional<body_part>> body_parts_of(const int monster_id) {
        using enum body_part;
        using parts = std::vector<std::optional<body_part>>;
        static const parts wyvern{head, neck, back, belly, tail, wings, legs};
        static const parts finned{head, neck, back_and_tail_fin, belly, tail, fins, legs};
        static const parts soft_wyvern{head, neck, body, std::nullopt, tail, wings, legs}; // Khezu and Gypceros
        static const parts fatalis{head, neck, back_and_tail, belly, std::nullopt, wings, legs};
        static const parts lao_shan{head, neck, std::nullopt, back, tail, belly, feet};
        static const parts crab{head, body, shell, legs, claws, arms};
        static const parts ape{head, front_legs, hind_legs, body, tail};
        static const parts elder{head, neck, back, tail, front_legs, hind_legs, wings};
        static const parts clawed{head, neck, belly, back, tail, front_legs, hind_legs}; // Tigrex and Akantor
        // by the numbers the game has for its monsters
        static const std::map<int, parts> all{
            {1, wyvern}, {6, wyvern}, {11, wyvern}, {14, wyvern}, {17, wyvern}, {22, wyvern}, {26, wyvern}, {37, wyvern}, {38, wyvern}, {40, wyvern},
            {41, wyvern}, {42, wyvern}, {43, wyvern}, {44, wyvern}, {47, wyvern}, {49, wyvern}, {78, wyvern}, {82, wyvern},
            {8, finned}, {21, finned}, {46, finned}, {83, finned}, {34, finned},
            {15, soft_wyvern}, {45, soft_wyvern}, {20, soft_wyvern}, {39, soft_wyvern},
            {2, fatalis}, {36, fatalis}, {71, fatalis},
            {7, lao_shan}, {50, lao_shan},
            {48, crab}, {86, crab}, {67, crab}, {87, crab}, {55, crab},
            {51, ape}, {52, ape}, {53, ape}, {84, ape}, {85, ape}, {89, ape},
            {25, {head, body}}, {63, {body, wings, tail}}, // Apceros and Remobra
            {54, elder}, {60, elder}, {64, elder}, {65, elder},
            {75, clawed}, {76, clawed},
            {33, {head, body, horn}},
            {58, {std::nullopt, std::nullopt, std::nullopt, body, std::nullopt, front_tentacles, side_tentacles}},
            {59, {head, neck, back, front_legs, hind_legs, wings, tail}},
            {81, {head, back, belly, blades, tail, front_legs, hind_legs}},
            {88, {head, back, belly, front_legs, hind_legs, std::nullopt, tail}},
        };
        const auto found = all.find(monster_id);
        return found != all.end() ? found->second : parts();
    }
} // user_data
