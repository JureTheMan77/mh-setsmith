//
// What the Peddling Granny has in some of her offers. Another one comes after every quest.
//

#ifndef MHFU_APP_OFFER_ROW_H
#define MHFU_APP_OFFER_ROW_H

#include <algorithm>
#include <array>
#include <optional>

namespace user_data {
    class offer_row {
    public:
        // the first one is only for a hunter with the downloaded extras
        static constexpr int OFFERS = 5;

        using prices_by_offer = std::array<std::optional<int>, OFFERS>;

    private:
        //// these fields cannot be changed
        int item_id;
        prices_by_offer prices;
        ////

    public:
        offer_row(const int item_id, const prices_by_offer& prices) : item_id(item_id), prices(prices) {
        }

        [[nodiscard]] int get_item_id() const {
            return item_id;
        }

        // nothing for an offer without the item
        [[nodiscard]] const prices_by_offer& get_prices() const {
            return prices;
        }

        // of one offer among those that can come, in percent
        [[nodiscard]] static constexpr int chance_of_offer(const bool with_extras) {
            return 100 / (with_extras ? OFFERS : OFFERS - 1);
        }

        // that an offer has the item, in percent
        [[nodiscard]] int chance(const bool with_extras) const {
            return chance_of_offer(with_extras) * static_cast<int>(std::count_if(prices.begin() + (with_extras ? 0 : 1), prices.end(), [](const std::optional<int>& price) { return price.has_value(); }));
        }
    };
} // user_data

#endif //MHFU_APP_OFFER_ROW_H
