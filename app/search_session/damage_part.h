//
// One line of what the damage of a weapon is made of.
//

#ifndef MHFU_APP_DAMAGE_PART_H
#define MHFU_APP_DAMAGE_PART_H

#include <utility>
#include <vector>

namespace user_data {
    enum class damage_source { attack, sharpness, critical_hits, element, arrows, critical_distance, normal_shot, bowgun };

    class damage_part {
    private:
        //// these fields cannot be changed
        damage_source source;
        int amount; // negative when it takes away
        std::vector<int> facts;
        ////

    public:
        damage_part(const damage_source source, const int amount, std::vector<int> facts) : source(source), amount(amount), facts(std::move(facts)) {
        }

        [[nodiscard]] damage_source get_source() const {
            return source;
        }

        [[nodiscard]] int get_amount() const {
            return amount;
        }

        // what it comes from:
        // attack        the average hit in tenths of a percent, the raw attack
        // sharpness     the hits in every colour, red first
        // critical_hits the lowest and the highest affinity of the hits
        // element       the share of a hit in tenths of a percent, the raw element, of dual blades with two attributes one for each sword
        // arrows        the charge level from 1, the raw attack
        // normal_shot   the raw attack
        [[nodiscard]] const std::vector<int>& get_facts() const {
            return facts;
        }

        [[nodiscard]] bool operator==(const damage_part&) const = default;
    };
} // user_data

#endif //MHFU_APP_DAMAGE_PART_H
