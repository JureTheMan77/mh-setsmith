//
// The shot of a bow at one charge level.
//

#ifndef MHFU_APP_BOW_SHOT_H
#define MHFU_APP_BOW_SHOT_H

namespace user_data {
    class bow_shot {
    private:
        //// these fields cannot be changed
        int kind;        // 0 to 4 Rapid 1 to 5, 5 to 9 Scatter 1 to 5, 10 to 14 Pierce 1 to 5
        bool from_skill; // only Capacity Up gives this level
        int bonus;       // percent a skill adds to its damage
        ////

    public:
        bow_shot(const int kind, const bool from_skill, const int bonus = 0) : kind(kind), from_skill(from_skill), bonus(bonus) {
        }

        [[nodiscard]] int get_kind() const {
            return kind;
        }

        [[nodiscard]] bool is_from_skill() const {
            return from_skill;
        }

        [[nodiscard]] int get_bonus() const {
            return bonus;
        }

        [[nodiscard]] bool operator==(const bow_shot&) const = default;
    };
} // user_data

#endif //MHFU_APP_BOW_SHOT_H
