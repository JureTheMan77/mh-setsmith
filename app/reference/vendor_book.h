//
// What everybody outside of the quests sells, trades and gives.
//

#ifndef MHFU_APP_VENDOR_BOOK_H
#define MHFU_APP_VENDOR_BOOK_H

#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "chance_row.h"
#include "common/sqlite_database.h"
#include "farm_place.h"
#include "farm_row.h"
#include "felyne_skill_row.h"
#include "gift_row.h"
#include "kitchen_table.h"
#include "offer_row.h"
#include "shop_row.h"
#include "trenya_item.h"
#include "trenya_row.h"
#include "unlock_rule.h"
#include "veggie_spot.h"
#include "veggie_trade.h"
#include "vendor.h"

namespace user_data {
    class vendor_book {
    private:
        std::map<vendor, std::vector<shop_row>> shops;
        std::vector<offer_row> offers;
        std::vector<gift_row> gifts;
        std::vector<std::string> trenya_places;
        std::map<std::pair<int, int>, std::vector<trenya_row>> trenya; // by place and cost
        std::vector<std::optional<unlock_rule>> farm_stages;
        std::map<farm_place, std::vector<std::vector<farm_row>>> farm; // by stage
        std::map<farm_place, unlock_rule> farm_openings;
        std::map<int, std::vector<veggie_trade>> veggie_trades; // by zone
        std::map<int, std::vector<veggie_spot>> veggie_spots; // by zone
        std::vector<chance_row> veggie_gifts;
        std::vector<kitchen_table> kitchen; // by the number of cooks less one
        std::vector<felyne_skill_row> skills;

        void load_shops(const common::sqlite_database& database, const std::map<int, unlock_rule>& rules);
        void load_offers(const common::sqlite_database& database);
        void load_trenya(const common::sqlite_database& database);
        void load_farm(const common::sqlite_database& database, const std::map<int, unlock_rule>& rules);
        void load_veggie_elder(const common::sqlite_database& database);
        void load_kitchen(const common::sqlite_database& database);

    public:
        // the second item of a trade, in percent
        static constexpr int SECOND_CHANCE = 20;

        // empty
        vendor_book() = default;
        explicit vendor_book(const common::sqlite_database& database);

        // in the order of the shop, empty for who is none
        [[nodiscard]] const std::vector<shop_row>& sold_by(vendor seller) const;

        // of the Peddling Granny, what comes only with the extras is last
        [[nodiscard]] const std::vector<offer_row>& get_offers() const {
            return offers;
        }

        [[nodiscard]] const std::vector<gift_row>& get_gifts() const {
            return gifts;
        }

        [[nodiscard]] const std::vector<std::string>& get_trenya_places() const {
            return trenya_places;
        }

        // the Pokke Points he takes
        [[nodiscard]] std::vector<int> trenya_costs() const;

        // empty for a cost he does not take
        [[nodiscard]] const std::vector<trenya_row>& brought_from(int place, int cost) const;

        // the same with the amounts of an item together, in the order of the items
        [[nodiscard]] std::vector<trenya_item> items_from(int place, int cost) const;

        // what opens the next lists of the farm, nothing for the first
        [[nodiscard]] const std::vector<std::optional<unlock_rule>>& get_farm_stages() const {
            return farm_stages;
        }

        // what a place waits for whatever the stage, nothing for one that is there from the start
        [[nodiscard]] std::optional<unlock_rule> farm_opened_by(farm_place place) const;

        [[nodiscard]] const std::vector<farm_row>& farm_gives(farm_place place, std::size_t stage) const;

        [[nodiscard]] const std::map<int, std::vector<veggie_trade>>& get_veggie_trades() const {
            return veggie_trades;
        }

        // by zone, two in one area, he is in one of them
        [[nodiscard]] const std::map<int, std::vector<veggie_spot>>& get_veggie_spots() const {
            return veggie_spots;
        }

        // to a hunter with nothing to trade
        [[nodiscard]] const std::vector<chance_row>& get_veggie_gifts() const {
            return veggie_gifts;
        }

        [[nodiscard]] const std::vector<kitchen_table>& get_kitchen() const {
            return kitchen;
        }

        [[nodiscard]] const std::vector<felyne_skill_row>& get_skills() const {
            return skills;
        }
    };
} // user_data

#endif //MHFU_APP_VENDOR_BOOK_H
