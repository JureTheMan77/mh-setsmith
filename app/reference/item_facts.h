//
// The numbers the game keeps about an item.
//

#ifndef MHFU_APP_ITEM_FACTS_H
#define MHFU_APP_ITEM_FACTS_H

namespace user_data {
    class item_facts {
    private:
        //// these fields cannot be changed
        int rarity;
        int carry;
        int price;
        int sell_price;
        int pokke_points;
        ////

    public:
        item_facts(const int rarity, const int carry, const int price, const int sell_price, const int pokke_points)
            : rarity(rarity), carry(carry), price(price), sell_price(sell_price), pokke_points(pokke_points) {
        }

        [[nodiscard]] int get_rarity() const {
            return rarity;
        }

        // how many the hunter has with them at most
        [[nodiscard]] int get_carry() const {
            return carry;
        }

        // whether anyone sells it or not
        [[nodiscard]] int get_price() const {
            return price;
        }

        [[nodiscard]] int get_sell_price() const {
            return sell_price;
        }

        // for one brought back from a quest, 0 when it gives none
        [[nodiscard]] int get_pokke_points() const {
            return pokke_points;
        }

        [[nodiscard]] bool operator==(const item_facts&) const = default;
    };
} // user_data

#endif //MHFU_APP_ITEM_FACTS_H
