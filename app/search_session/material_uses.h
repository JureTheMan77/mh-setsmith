//
// How much gear the smithy needs a material for.
//

#ifndef MHFU_APP_MATERIAL_USES_H
#define MHFU_APP_MATERIAL_USES_H

namespace user_data {
    class material_uses {
    private:
        //// these fields cannot be changed
        int weapons = 0;
        int pieces = 0;
        int decorations = 0;
        bool armor_upgrades = false;
        ////

    public:
        // an item the smithy does not take
        material_uses() = default;

        material_uses(const int weapons, const int pieces, const int decorations, const bool armor_upgrades)
            : weapons(weapons), pieces(pieces), decorations(decorations), armor_upgrades(armor_upgrades) {
        }

        // forged or upgraded, each once
        [[nodiscard]] int get_weapons() const {
            return weapons;
        }

        [[nodiscard]] int get_pieces() const {
            return pieces;
        }

        [[nodiscard]] int get_decorations() const {
            return decorations;
        }

        // whether it raises the level of armor
        [[nodiscard]] bool is_for_armor_upgrades() const {
            return armor_upgrades;
        }

        [[nodiscard]] bool operator==(const material_uses&) const = default;
    };
} // user_data

#endif //MHFU_APP_MATERIAL_USES_H
