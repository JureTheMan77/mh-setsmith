//
// Two items the hunter combines into a third.
//

#ifndef MHFU_APP_ITEM_COMBINATION_H
#define MHFU_APP_ITEM_COMBINATION_H

namespace user_data {
    class item_combination {
    private:
        //// these fields cannot be changed
        int first; // item ids
        int second;
        int result;
        int chance;
        int least;
        int most;
        bool alchemy;
        ////

    public:
        item_combination(const int first, const int second, const int result, const int chance, const int least, const int most, const bool alchemy)
            : first(first), second(second), result(result), chance(chance), least(least), most(most), alchemy(alchemy) {
        }

        [[nodiscard]] int get_first() const {
            return first;
        }

        [[nodiscard]] int get_second() const {
            return second;
        }

        // what goes with one of the two
        [[nodiscard]] int other_than(const int item_id) const {
            return item_id == first ? second : first;
        }

        [[nodiscard]] int get_result() const {
            return result;
        }

        // in percent, without books and skills
        [[nodiscard]] int get_chance() const {
            return chance;
        }

        // how many of the result
        [[nodiscard]] int get_least() const {
            return least;
        }

        [[nodiscard]] int get_most() const {
            return most;
        }

        // whether it needs the skill Alchemy or its book
        [[nodiscard]] bool is_alchemy() const {
            return alchemy;
        }
    };
} // user_data

#endif //MHFU_APP_ITEM_COMBINATION_H
