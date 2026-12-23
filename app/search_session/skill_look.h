//
// What stands for a skill in a list: its decorations, or without one the armor pieces that give it
//

#ifndef MHFU_APP_SKILL_LOOK_H
#define MHFU_APP_SKILL_LOOK_H

#include <map>
#include <optional>
#include <string>

#include "loaded_game.h"

namespace user_data {
    class skill_look {
    private:
        std::optional<int> decoration_colour;
        int piece_rarity;

    public:
        skill_look(const std::optional<int> decoration_colour, const int piece_rarity) : decoration_colour(decoration_colour), piece_rarity(piece_rarity) {
        }

        // 0xRRGGBB of the decorations that raise the skill, nothing without one
        [[nodiscard]] std::optional<int> get_decoration_colour() const {
            return decoration_colour;
        }

        // the lowest rarity of the pieces that give the skill, 0 without one
        [[nodiscard]] int get_piece_rarity() const {
            return piece_rarity;
        }

        [[nodiscard]] bool operator==(const skill_look& other) const = default;
    };

    // by the name of every positive threshold, a negative one has no look
    [[nodiscard]] std::map<std::string, skill_look> skill_looks_of(const loaded_game& game);
} // user_data

#endif //MHFU_APP_SKILL_LOOK_H
