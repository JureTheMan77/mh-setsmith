//
// The coatings of a bow that add to its damage.
//

#ifndef MHFU_APP_BOW_COATINGS_H
#define MHFU_APP_BOW_COATINGS_H

namespace user_data {
    class bow_coatings {
    private:
        //// these fields cannot be changed
        bool power = false;
        bool poison = false;
        bool poison_improved = false;
        ////

    public:
        // a bow that takes none of them
        bow_coatings() = default;

        bow_coatings(const bool power, const bool poison, const bool poison_improved) : power(power), poison(poison), poison_improved(poison_improved) {
        }

        [[nodiscard]] bool has_power() const {
            return power;
        }

        [[nodiscard]] bool has_poison() const {
            return poison;
        }

        // whether the bow raises the poison
        [[nodiscard]] bool is_poison_improved() const {
            return poison_improved;
        }
    };
} // user_data

#endif //MHFU_APP_BOW_COATINGS_H
