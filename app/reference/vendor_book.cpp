#include "vendor_book.h"

#include <algorithm>
#include <array>
#include <stdexcept>
#include <string_view>

#include "named_value.h"

namespace {
    using user_data::farm_place;
    using user_data::food_kind;
    using user_data::gift_deed;
    using user_data::meal_effect;
    using user_data::unlock_rule;
    using user_data::vendor;
    using user_data::villager;

    vendor shop_named(const std::string& name) {
        using enum vendor;
        return user_data::named_value(std::to_array<std::pair<std::string_view, vendor>>({{"village", village_shop}, {"guild", guild_shop}, {"points", points}}), name);
    }

    farm_place farm_place_named(const std::string& name) {
        using enum farm_place;
        return user_data::named_value(std::to_array<std::pair<std::string_view, farm_place>>({{"mine", mine}, {"bugs", bugs}, {"net", net}, {"field", field}, {"field_red", field_red}, {"field_green", field_green}, {"field_yellow", field_yellow}, {"cave", cave}}), name);
    }

    food_kind food_named(const std::string& name) {
        using enum food_kind;
        return user_data::named_value(std::to_array<std::pair<std::string_view, food_kind>>({{"meat", meat}, {"vegetable", vegetable}, {"fish", fish}, {"bran", bran}, {"fruit", fruit}, {"milk", milk}, {"drink", drink}}), name);
    }

    meal_effect effect_named(const std::string& name) {
        using enum meal_effect;
        return user_data::named_value(std::to_array<std::pair<std::string_view, meal_effect>>({{"attack", attack}, {"defence", defence}, {"health", health}, {"stamina", stamina}, {"fire", fire}, {"water", water}, {"thunder", thunder}, {"ice", ice}, {"dragon", dragon}}), name);
    }

    villager villager_named(const std::string& name) {
        using enum villager;
        return user_data::named_value(std::to_array<std::pair<std::string_view, villager>>({{"chief", chief}, {"artisan", artisan}, {"granny", granny}, {"trenya", trenya}, {"nekoht", nekoht}, {"kitchen", kitchen}, {"comrade", comrade}, {"manager", manager}}), name);
    }

    gift_deed deed_named(const std::string& name) {
        using enum gift_deed;
        return user_data::named_value(std::to_array<std::pair<std::string_view, gift_deed>>({{"alchemy", alchemy}, {"slain", slain}, {"points_spent", points_spent}, {"meals", meals}, {"comrade_level", comrade_level}, {"comrade_given", comrade_given},
                                                                                            {"rewards_with_one", rewards_with_one}, {"rewards_with_one_further", rewards_with_one_further}, {"rewards", rewards}, {"rewards_by_rank", rewards_by_rank}}), name);
    }

    std::map<int, unlock_rule> read_rules(const common::sqlite_database& database) {
        std::map<int, std::vector<int>> quests;
        common::sqlite_statement needed = database.prepare("SELECT UNLOCK_ID, QUEST_ID FROM UNLOCK_QUEST ORDER BY UNLOCK_ID, POSITION");
        while (needed.step()) {
            quests[needed.column_int(0)].push_back(needed.column_int(1));
        }
        std::map<int, unlock_rule> out;
        common::sqlite_statement rules = database.prepare("SELECT ID, ANY_QUEST FROM UNLOCK");
        while (rules.step()) {
            out.emplace(rules.column_int(0), unlock_rule(rules.column_int(1) != 0, quests.at(rules.column_int(0))));
        }
        return out;
    }

    std::optional<unlock_rule> rule_in(const common::sqlite_statement& row, const int column, const std::map<int, unlock_rule>& rules) {
        return row.column_is_null(column) ? std::nullopt : std::optional(rules.at(row.column_int(column)));
    }

    // what is not there gives nothing
    template <typename Key, typename Row>
    const std::vector<Row>& rows_of(const std::map<Key, std::vector<Row>>& all, const Key& key) {
        static const std::vector<Row> none;
        const auto found = all.find(key);
        return found != all.end() ? found->second : none;
    }
}

user_data::vendor_book::vendor_book(const common::sqlite_database& database) {
    const std::map<int, unlock_rule> rules = read_rules(database);
    load_shops(database, rules);
    load_offers(database);
    load_trenya(database);
    load_farm(database, rules);
    load_veggie_elder(database);
    load_kitchen(database);
}

void user_data::vendor_book::load_shops(const common::sqlite_database& database, const std::map<int, unlock_rule>& rules) {
    common::sqlite_statement sold = database.prepare("SELECT SHOP, ITEM_ID, PRICE, UNLOCK_ID FROM SHOP_ITEM ORDER BY SHOP, POSITION");
    while (sold.step()) {
        shops[shop_named(sold.column_text(0))].emplace_back(sold.column_int(1), sold.column_int(2), rule_in(sold, 3, rules));
    }
    common::sqlite_statement given = database.prepare("SELECT GIVER, ITEM_ID, AMOUNT, UNLOCK_ID, DEED, DEED_NUMBER FROM GIFT ORDER BY POSITION");
    while (given.step()) {
        gifts.emplace_back(villager_named(given.column_text(0)), given.column_int(1), given.column_int(2), rule_in(given, 3, rules),
                           given.column_is_null(4) ? std::nullopt : std::optional(gift_reason(deed_named(given.column_text(4)), given.column_int(5))));
    }
}

void user_data::vendor_book::load_offers(const common::sqlite_database& database) {
    std::vector<std::pair<int, offer_row::prices_by_offer>> found;
    common::sqlite_statement offered = database.prepare("SELECT OFFER, ITEM_ID, PRICE FROM TRAVELLER_ITEM ORDER BY OFFER = 0, OFFER, POSITION");
    while (offered.step()) {
        const int item = offered.column_int(1);
        const auto same = std::ranges::find(found, item, &std::pair<int, offer_row::prices_by_offer>::first);
        (same != found.end() ? *same : found.emplace_back(item, offer_row::prices_by_offer{})).second.at(static_cast<std::size_t>(offered.column_int(0))) = offered.column_int(2);
    }
    for (const auto& [item, prices] : found) {
        offers.emplace_back(item, prices);
    }
}

void user_data::vendor_book::load_trenya(const common::sqlite_database& database) {
    common::sqlite_statement places = database.prepare("SELECT NAME FROM TRENYA_PLACE ORDER BY ID");
    while (places.step()) {
        trenya_places.push_back(places.column_text(0));
    }
    common::sqlite_statement brought = database.prepare("SELECT PLACE_ID, COST, ITEM_ID, AMOUNT, CHANCE FROM TRENYA_ITEM ORDER BY PLACE_ID, COST, ITEM_ID, AMOUNT");
    while (brought.step()) {
        trenya[{brought.column_int(0), brought.column_int(1)}].emplace_back(brought.column_int(2), brought.column_int(3), brought.column_double(4));
    }
}

void user_data::vendor_book::load_farm(const common::sqlite_database& database, const std::map<int, unlock_rule>& rules) {
    // the mine has the most lists, the others change with the same quests
    std::vector<std::optional<int>> opened_by;
    common::sqlite_statement stages = database.prepare("SELECT DISTINCT LEVEL, UNLOCK_ID FROM FARM_ITEM WHERE PLACE = 'mine' ORDER BY LEVEL");
    while (stages.step()) {
        opened_by.push_back(stages.column_is_null(1) ? std::nullopt : std::optional(stages.column_int(1)));
        farm_stages.push_back(rule_in(stages, 1, rules));
    }
    common::sqlite_statement given = database.prepare("SELECT PLACE, LEVEL, UNLOCK_ID, ITEM_ID, AMOUNT, LEAST, MOST FROM FARM_ITEM ORDER BY PLACE, LEVEL, POSITION");
    while (given.step()) {
        const auto level = static_cast<std::size_t>(given.column_int(1));
        const farm_place place = farm_place_named(given.column_text(0));
        if (level == 0 && !given.column_is_null(2)) {
            farm_openings.emplace(place, *rule_in(given, 2, rules));
        }
        else if (opened_by.at(level) != (given.column_is_null(2) ? std::nullopt : std::optional(given.column_int(2)))) {
            throw std::runtime_error("The places of the farm change with different quests");
        }
        std::vector<std::vector<farm_row>>& lists = farm[place];
        lists.resize(std::max(lists.size(), level + 1));
        lists.at(level).emplace_back(given.column_int(3), given.column_int(4), given.column_double(5), given.column_double(6));
    }
}

void user_data::vendor_book::load_veggie_elder(const common::sqlite_database& database) {
    common::sqlite_statement trades = database.prepare("SELECT MAP_ID, GIVEN_ID, FIRST_ID, SECOND_ID FROM VEGGIE_TRADE ORDER BY MAP_ID, POSITION");
    while (trades.step()) {
        veggie_trades[trades.column_int(0)].emplace_back(trades.column_int(1), trades.column_int(2), trades.column_int(3));
    }
    common::sqlite_statement places = database.prepare("SELECT MAP_ID, AREA, PICTURE_X, PICTURE_Y FROM VEGGIE_SPOT ORDER BY MAP_ID, POSITION");
    while (places.step()) {
        veggie_spots[places.column_int(0)].emplace_back(places.column_int(1), picture_spot(places.column_double(2), places.column_double(3)));
    }
    common::sqlite_statement given = database.prepare("SELECT ITEM_ID, CHANCE FROM VEGGIE_GIFT ORDER BY POSITION");
    while (given.step()) {
        veggie_gifts.emplace_back(given.column_int(0), 1, given.column_int(1));
    }
}

void user_data::vendor_book::load_kitchen(const common::sqlite_database& database) {
    std::map<int, std::vector<ingredient_row>> ingredients;
    common::sqlite_statement food = database.prepare("SELECT COOKS, NAME, KIND, COOK_LEVEL FROM INGREDIENT ORDER BY ID");
    while (food.step()) {
        ingredients[food.column_int(0)].emplace_back(food.column_text(1), food_named(food.column_text(2)), food.column_int(3));
    }
    std::map<int, std::map<std::pair<food_kind, food_kind>, std::map<meal_effect, int>>> effects;
    common::sqlite_statement cooked = database.prepare("SELECT COOKS, FIRST_KIND, SECOND_KIND, EFFECT, VALUE FROM MEAL");
    while (cooked.step()) {
        effects[cooked.column_int(0)][{food_named(cooked.column_text(1)), food_named(cooked.column_text(2))}].emplace(effect_named(cooked.column_text(3)), cooked.column_int(4));
    }
    common::sqlite_statement prices = database.prepare("SELECT COOKS, PRICE FROM MEAL_PRICE ORDER BY COOKS");
    while (prices.step()) {
        const int cooks = prices.column_int(0);
        std::vector<meal_row> meals;
        for (const auto& [pair, does] : effects[cooks]) {
            meals.emplace_back(pair.first, pair.second, std::vector<std::pair<meal_effect, int>>(does.begin(), does.end()));
        }
        kitchen.emplace_back(prices.column_int(1), std::move(ingredients[cooks]), std::move(meals));
    }
    common::sqlite_statement known = database.prepare("SELECT NAME, DESCRIPTION FROM FELYNE_SKILL ORDER BY ID");
    while (known.step()) {
        skills.emplace_back(known.column_text(0), known.column_text(1));
    }
}

const std::vector<user_data::shop_row>& user_data::vendor_book::sold_by(const vendor seller) const {
    return rows_of(shops, seller);
}

std::vector<int> user_data::vendor_book::trenya_costs() const {
    std::vector<int> out;
    for (const auto& [where, rows] : trenya) {
        if (where.first == 0) {
            out.push_back(where.second);
        }
    }
    return out;
}

const std::vector<user_data::trenya_row>& user_data::vendor_book::brought_from(const int place, const int cost) const {
    return rows_of(trenya, {place, cost});
}

std::vector<user_data::trenya_item> user_data::vendor_book::items_from(const int place, const int cost) const {
    std::map<int, std::vector<trenya_row>> by_item;
    for (const trenya_row& row : brought_from(place, cost)) {
        by_item[row.get_item_id()].push_back(row);
    }
    std::vector<trenya_item> out;
    for (auto& [item, rows] : by_item) {
        out.emplace_back(std::move(rows));
    }
    std::ranges::stable_sort(out, std::ranges::greater(), &trenya_item::get_chance);
    return out;
}

std::optional<user_data::unlock_rule> user_data::vendor_book::farm_opened_by(const farm_place place) const {
    const auto found = farm_openings.find(place);
    return found != farm_openings.end() ? std::optional(found->second) : std::nullopt;
}

const std::vector<user_data::farm_row>& user_data::vendor_book::farm_gives(const farm_place place, const std::size_t stage) const {
    static const std::vector<farm_row> none;
    const auto found = farm.find(place);
    // the last list that is reached stays
    return found != farm.end() ? found->second.at(std::min(stage, found->second.size() - 1)) : none;
}
