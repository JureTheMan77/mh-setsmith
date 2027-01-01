#include "guide_tables.h"

#include <algorithm>
#include <cstddef>
#include <format>
#include <iterator>
#include <map>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <tuple>
#include <utility>

#include "common/string_tools.h"

namespace {
    using model::value;

    // every different list of chances once
    class chance_lists {
    private:
        std::map<game::chance_list, int> ids;
        model::table lists = {"CHANCE_LIST", {"ID"}, {}};
        model::table items = {"CHANCE_LIST_ITEM", {"LIST_ID", "POSITION", "ITEM_ID", "AMOUNT", "CHANCE"}, {}};

    public:
        [[nodiscard]] value id_of(const game::chance_list& list) {
            const auto [found, added] = ids.emplace(list, static_cast<int>(ids.size()) + 1);
            const value id = value::number(found->second);
            if (added) {
                lists.rows.push_back({id});
                long long position = 0;
                for (const game::chance_item& one : list) {
                    items.rows.push_back({id, value::number(position++), value::number(one.item_index), value::number(one.amount), value::number(one.chance)});
                }
            }
            return id;
        }

        void hand_over(std::vector<model::table>& out) {
            out.push_back(std::move(lists));
            out.push_back(std::move(items));
        }
    };

    std::string rank_name(const game::guide_rank rank) {
        switch (rank) {
            case game::guide_rank::first: return "first";
            case game::guide_rank::low: return "low";
            case game::guide_rank::high: return "high";
            case game::guide_rank::g: return "g";
            case game::guide_rank::treasure: return "treasure";
            case game::guide_rank::training: return "training";
        }
        throw std::logic_error("A rank without a name");
    }

    std::string giver_name(const game::quest_giver giver) {
        switch (giver) {
            case game::quest_giver::village: return "village";
            case game::quest_giver::nekoht: return "nekoht";
            case game::quest_giver::guild: return "guild";
            case game::quest_giver::event: return "event";
            case game::quest_giver::challenge: return "challenge";
            case game::quest_giver::treasure: return "treasure";
            case game::quest_giver::training: return "training";
        }
        throw std::logic_error("A giver of quests without a name");
    }

    std::string type_name(const game::quest_type type) {
        switch (type) {
            case game::quest_type::slaying: return "slaying";
            case game::quest_type::gathering: return "gathering";
            case game::quest_type::hunting: return "hunting";
            case game::quest_type::special: return "special";
            case game::quest_type::treasure: return "treasure";
            case game::quest_type::epic: return "epic";
        }
        throw std::logic_error("A type of quests without a name");
    }

    std::string attack_name(const game::attack_kind kind) {
        switch (kind) {
            case game::attack_kind::cut: return "cut";
            case game::attack_kind::impact: return "impact";
            case game::attack_kind::fire: return "fire";
            case game::attack_kind::water: return "water";
            case game::attack_kind::thunder: return "thunder";
            case game::attack_kind::ice: return "ice";
            case game::attack_kind::dragon: return "dragon";
        }
        throw std::logic_error("A kind of attack without a name");
    }

    std::string kind_name(const game::reward_kind kind) {
        switch (kind) {
            case game::reward_kind::main: return "main";
            case game::reward_kind::extra: return "extra";
            case game::reward_kind::slain: return "slain";
            case game::reward_kind::hunted: return "hunted";
            case game::reward_kind::minutes: return "minutes";
            case game::reward_kind::points: return "points";
        }
        throw std::logic_error("A kind of reward without a name");
    }

    std::string place_name(const game::carve_place place) {
        switch (place) {
            case game::carve_place::body: return "body";
            case game::carve_place::tail: return "tail";
            case game::carve_place::back: return "back";
            case game::carve_place::feigned: return "feigned";
            case game::carve_place::dropped: return "dropped";
        }
        throw std::logic_error("A place to carve without a name");
    }

    std::string status_name(const game::status kind) {
        switch (kind) {
            case game::status::paralysis: return "paralysis";
            case game::status::stun: return "stun";
            case game::status::sleep: return "sleep";
        }
        throw std::logic_error("A status without a name");
    }

    std::string gather_name(const game::gather_kind kind) {
        switch (kind) {
            case game::gather_kind::gather: return "gather";
            case game::gather_kind::mine: return "mine";
            case game::gather_kind::bugs: return "bugs";
        }
        throw std::logic_error("A kind of gathering without a name");
    }

    // the lists of the game repeat some quests
    std::map<int, const game::quest*> quests_by_id(const game::data& from_game) {
        std::map<int, const game::quest*> out;
        for (const std::vector<game::quest>* const list : {&from_game.quests, &from_game.event_quests}) {
            for (const game::quest& quest : *list) {
                const auto [found, added] = out.emplace(quest.id, &quest);
                if (!added && found->second->name != quest.name) {
                    throw std::runtime_error(std::format("The quest {} is called both {} and {}", quest.id, found->second->name, quest.name));
                }
                if (!util::string_tools::is_valid_utf8(quest.name)) {
                    throw std::runtime_error(std::format("The name of quest {} is not valid UTF-8", quest.id));
                }
            }
        }
        return out;
    }

    void add_quests(const game::data& from_game, chance_lists& lists, std::vector<model::table>& out) {
        model::table quests = {"QUESTS", {"ID", "NAME", "GIVER", "RANK", "STARS", "MAP_ID", "GOAL", "FAILURE", "DESCRIPTION", "CLIENT", "FEE", "REWARD", "PENALTY", "FRAMES", "REQUIREMENT", "TYPE", "CLEAR_BIT", "MONSTERS"}, {}};
        model::table rewards = {"QUEST_REWARD", {"QUEST_ID", "POSITION", "KIND", "CONDITION", "LIST_ID"}, {}};
        model::table supplies = {"QUEST_SUPPLY", {"QUEST_ID", "POSITION", "ITEM_ID", "AMOUNT"}, {}};
        for (const auto& [number, quest] : quests_by_id(from_game)) {
            const value id = value::number(number);
            quests.rows.push_back({id, value::text(util::string_tools::trim(quest->name)), value::text(giver_name(quest->giver)), value::text(rank_name(quest->rank)), value::number(quest->stars),
                                   value::number(quest->map), value::text(quest->goal), value::text(quest->failure), value::text(quest->description), value::text(quest->client), value::number(quest->fee),
                                   value::number(quest->reward), value::number(quest->penalty), value::number(quest->frames), quest->requirement.empty() ? value::null() : value::text(quest->requirement), value::text(type_name(quest->type)),
                                   quest->clear_bit ? value::number(*quest->clear_bit) : value::null(), value::text(quest->monsters)});
            long long position = 0;
            for (const game::quest_reward& reward : quest->rewards) {
                rewards.rows.push_back({id, value::number(position++), value::text(kind_name(reward.kind)), reward.condition == 0 ? value::null() : value::number(reward.condition), lists.id_of(reward.list)});
            }
            position = 0;
            for (const game::supply& supply : quest->supplies) {
                supplies.rows.push_back({id, value::number(position++), value::number(supply.item_index), value::number(supply.amount)});
            }
        }
        for (model::table* const one : {&quests, &rewards, &supplies}) {
            out.push_back(std::move(*one));
        }
    }

    void add_creatures(const game::data& from_game, std::vector<model::table>& out) {
        model::table creatures = {"CREATURE", {"ID", "NAME", "ICON", "LARGE", "TYPE"}, {}};
        model::table parts = {"CREATURE_PART", {"CREATURE_ID", "POSITION", "CUT", "IMPACT", "SHOT", "FIRE", "WATER", "ICE", "THUNDER", "DRAGON", "STUN"}, {}};
        model::table statuses = {"CREATURE_STATUS", {"CREATURE_ID", "STATUS", "THRESHOLD", "GROWTH", "DRAIN", "DRAIN_FRAMES"}, {}};
        model::table breaks = {"CREATURE_BREAK", {"CREATURE_ID", "POSITION", "NUMBER", "PART", "TIMES", "BELOW", "ALL_OF_THEM", "FALLS_OFF"}, {}};
        model::table needs = {"CREATURE_BREAK_NEED", {"CREATURE_ID", "POSITION", "KIND"}, {}};
        for (const game::creature& one : from_game.creatures) {
            const value id = value::number(one.kind);
            creatures.rows.push_back({id, value::text(util::string_tools::trim(one.name)), value::number(one.icon), value::flag(one.large), value::text(one.type)});
            for (const auto& [number, part] : one.parts) {
                parts.rows.push_back({id, value::number(number), value::number(part.cut), value::number(part.impact), value::number(part.shot), value::number(part.fire), value::number(part.water), value::number(part.ice),
                                      value::number(part.thunder), value::number(part.dragon), value::number(part.stun)});
            }
            const auto maybe = [](const std::optional<int>& what) { return what ? value::number(*what) : value::null(); };
            for (std::size_t position = 0; position < one.breaks.size(); position++) {
                const game::creature_break& broken = one.breaks[position];
                const value at = value::number(static_cast<long long>(position));
                breaks.rows.push_back({id, at, maybe(broken.number), value::number(broken.part), value::number(broken.times), maybe(broken.below), value::flag(broken.all_of_them), value::flag(broken.falls_off)});
                for (const game::attack_kind need : broken.needs) {
                    needs.rows.push_back({id, at, value::text(attack_name(need))});
                }
            }
            if (one.poison.threshold > 0) {
                statuses.rows.push_back({id, value::text("poison"), value::number(one.poison.threshold), value::number(one.poison.growth), value::number(one.poison.drain), value::number(one.poison.drain_frames)});
            }
            for (const game::monster_status& status : one.statuses) {
                statuses.rows.push_back({id, value::text(status_name(status.kind)), value::number(status.threshold), value::number(status.growth), value::number(status.drain), value::number(status.drain_frames)});
            }
        }
        for (model::table* const one : {&creatures, &parts, &breaks, &needs, &statuses}) {
            out.push_back(std::move(*one));
        }
    }

    void add_routes(const game::data& from_game, std::vector<model::table>& out) {
        model::table routes = {"ROUTE", {"ID", "CREATURE_ID", "MAP_ID", "SLEEPS", "NEST_AREA", "NEST_X", "NEST_Y"}, {}};
        for (const game::creature_route& route : from_game.routes) {
            routes.rows.push_back({value::number(static_cast<long long>(routes.rows.size()) + 1), value::number(route.kind), value::number(route.map), value::flag(route.sleeps),
                                   route.nest ? value::number(route.nest->area) : value::null(), route.nest ? value::real(route.nest->spot.x) : value::null(), route.nest ? value::real(route.nest->spot.y) : value::null()});
        }
        out.push_back(std::move(routes));
        std::ranges::move(model::walk_tables(from_game.routes), std::back_inserter(out));
    }

    void add_quest_monsters(const game::data& from_game, std::vector<model::table>& out) {
        model::table placed = {"QUEST_MONSTER", {"QUEST_ID", "POSITION", "CREATURE_ID", "AREA", "HEALTH", "PICTURE_X", "PICTURE_Y", "ROUTE_ID"}, {}};
        for (const auto& [number, quest] : quests_by_id(from_game)) {
            // the small ones stand in it once for every time
            std::set<std::tuple<int, int, double, double, int>> seen;
            for (const game::quest_creature& one : quest->creatures) {
                if (seen.emplace(one.kind, one.area, one.x, one.z, one.health).second) {
                    placed.rows.push_back({value::number(number), value::number(static_cast<long long>(seen.size()) - 1), value::number(one.kind), value::number(one.area), value::number(one.health), value::real(one.spot.x), value::real(one.spot.y),
                                           one.route ? value::number(static_cast<long long>(*one.route) + 1) : value::null()});
                }
            }
        }
        model::table targets = {"QUEST_TARGET", {"QUEST_ID", "POSITION", "CREATURE_ID", "COUNT"}, {}};
        for (const auto& [number, quest] : quests_by_id(from_game)) {
            long long position = 0;
            for (const game::quest_target& one : quest->targets) {
                targets.rows.push_back({value::number(number), value::number(position++), value::number(one.kind), value::number(one.count)});
            }
        }
        out.push_back(std::move(placed));
        out.push_back(std::move(targets));
    }

    void add_maps(const game::data& from_game, std::vector<model::table>& out) {
        model::table pictures = {"MAP_PICTURE", {"ID", "WIDTH", "HEIGHT", "PIXELS"}, {}};
        std::map<std::size_t, int> ids;
        for (const auto& [subfile, image] : from_game.map_pictures) {
            const int id = static_cast<int>(ids.size()) + 1;
            ids.emplace(subfile, id);
            pictures.rows.push_back({value::number(id), value::number(image.width), value::number(image.height), value::blob(image.pixels)});
        }
        model::table maps = {"MAP", {"ID", "NAME", "PICTURE_ID", "SIGN"}, {}};
        model::table areas = {"MAP_AREA", {"MAP_ID", "AREA", "LABEL"}, {}};
        for (const game::map_sheet& map : from_game.maps) {
            maps.rows.push_back({value::number(map.number), value::text(map.name), value::number(ids.at(map.picture)), value::number(map.sign)});
            for (std::size_t area = 0; area < map.areas.size(); area++) {
                const std::optional<int> label = map.areas[area].label;
                areas.rows.push_back({value::number(map.number), value::number(static_cast<long long>(area)), label ? value::number(*label) : value::null()});
            }
        }
        model::table cards = {"CARD_PICTURE", {"NAME", "WIDTH", "HEIGHT", "PIXELS"}, {}};
        for (const auto& [name, image] : from_game.card_pictures) {
            cards.rows.push_back({value::text(name), value::number(image.width), value::number(image.height), value::blob(image.pixels)});
        }
        for (model::table* const one : {&pictures, &maps, &areas, &cards}) {
            out.push_back(std::move(*one));
        }
    }

    // nothing where the point is not in the quest
    using gathered = std::optional<game::chance_list>;
    // the area, the kind and the place in the room
    using point_key = std::tuple<int, game::gather_kind, double, double>;

    point_key key_of(const game::quest_point& point) {
        return {point.area, point.kind, point.x, point.z};
    }

    gathered found_at(const game::quest& quest, const point_key& key) {
        for (const game::quest_point& point : quest.points) {
            if (key_of(point) == key) {
                return point.list;
            }
        }
        return std::nullopt;
    }

    // what most of the quests have
    gathered usual_of(const std::vector<const game::quest*>& quests, const point_key& key) {
        std::map<gathered, int> counts;
        for (const game::quest* quest : quests) {
            counts[found_at(*quest, key)]++;
        }
        return std::ranges::max_element(counts, {}, &std::pair<const gathered, int>::second)->first;
    }

    void add_points(const game::data& from_game, chance_lists& lists, std::vector<model::table>& out) {
        model::table points = {"GATHER_POINT", {"ID", "MAP_ID", "AREA", "KIND", "X", "Y"}, {}};
        model::table usual_lists = {"GATHER_LIST", {"POINT_ID", "RANK", "LIST_ID"}, {}};
        model::table others = {"QUEST_GATHER", {"QUEST_ID", "POINT_ID", "LIST_ID"}, {}};
        std::map<int, std::map<game::guide_rank, std::vector<const game::quest*>>> quests_of;
        std::map<int, std::map<point_key, game::picture_spot>> points_of;
        for (const auto& [number, quest] : quests_by_id(from_game)) {
            quests_of[quest->map][quest->rank].push_back(quest);
            for (const game::quest_point& point : quest->points) {
                points_of[quest->map].emplace(key_of(point), point.spot);
            }
        }
        long long id = 0;
        for (const auto& [map, known] : points_of) {
            for (const auto& [key, spot] : known) {
                points.rows.push_back({value::number(++id), value::number(map), value::number(std::get<int>(key)), value::text(gather_name(std::get<game::gather_kind>(key))), value::real(spot.x), value::real(spot.y)});
                for (const auto& [rank, quests] : quests_of.at(map)) {
                    const gathered usual = usual_of(quests, key);
                    if (usual) {
                        usual_lists.rows.push_back({value::number(id), value::text(rank_name(rank)), lists.id_of(*usual)});
                    }
                    for (const game::quest* quest : quests) {
                        if (const gathered here = found_at(*quest, key); here != usual) {
                            others.rows.push_back({value::number(quest->id), value::number(id), here ? lists.id_of(*here) : value::null()});
                        }
                    }
                }
            }
        }
        for (model::table* const one : {&points, &usual_lists, &others}) {
            out.push_back(std::move(*one));
        }
    }

    // every different condition once
    class unlocks {
    private:
        std::map<game::unlock, int> ids;
        model::table conditions = {"UNLOCK", {"ID", "ANY_QUEST"}, {}};
        model::table quests = {"UNLOCK_QUEST", {"UNLOCK_ID", "POSITION", "QUEST_ID"}, {}};

    public:
        // nothing for what is there from the start
        [[nodiscard]] value id_of(const game::unlock& after) {
            if (after.quests.empty()) {
                return value::null();
            }
            const auto [found, added] = ids.emplace(after, static_cast<int>(ids.size()) + 1);
            const value id = value::number(found->second);
            if (added) {
                conditions.rows.push_back({id, value::number(after.any ? 1 : 0)});
                long long position = 0;
                for (const int quest : after.quests) {
                    quests.rows.push_back({id, value::number(position++), value::number(quest)});
                }
            }
            return id;
        }

        void hand_over(std::vector<model::table>& out) {
            out.push_back(std::move(conditions));
            out.push_back(std::move(quests));
        }
    };

    std::string shop_name(const game::shop seller) {
        switch (seller) {
            case game::shop::village: return "village";
            case game::shop::guild: return "guild";
            case game::shop::points: return "points";
        }
        throw std::logic_error("A shop without a name");
    }

    std::string farm_name(const game::farm_place place) {
        switch (place) {
            case game::farm_place::mine: return "mine";
            case game::farm_place::bugs: return "bugs";
            case game::farm_place::net: return "net";
            case game::farm_place::field: return "field";
            case game::farm_place::field_red: return "field_red";
            case game::farm_place::field_green: return "field_green";
            case game::farm_place::field_yellow: return "field_yellow";
            case game::farm_place::cave: return "cave";
        }
        throw std::logic_error("A place of the farm without a name");
    }

    std::string villager_name(const game::villager giver) {
        switch (giver) {
            case game::villager::chief: return "chief";
            case game::villager::artisan: return "artisan";
            case game::villager::granny: return "granny";
            case game::villager::trenya: return "trenya";
            case game::villager::nekoht: return "nekoht";
            case game::villager::kitchen: return "kitchen";
            case game::villager::comrade: return "comrade";
            case game::villager::manager: return "manager";
        }
        throw std::logic_error("A villager without a name");
    }

    std::string deed_name(const game::deed kind) {
        switch (kind) {
            case game::deed::alchemy: return "alchemy";
            case game::deed::slain: return "slain";
            case game::deed::points_spent: return "points_spent";
            case game::deed::meals: return "meals";
            case game::deed::comrade_level: return "comrade_level";
            case game::deed::comrade_given: return "comrade_given";
            case game::deed::rewards_with_one: return "rewards_with_one";
            case game::deed::rewards_with_one_further: return "rewards_with_one_further";
            case game::deed::rewards: return "rewards";
            case game::deed::rewards_by_rank: return "rewards_by_rank";
        }
        throw std::logic_error("A deed without a name");
    }

    std::string food_name(const game::food_kind kind) {
        switch (kind) {
            case game::food_kind::meat: return "meat";
            case game::food_kind::vegetable: return "vegetable";
            case game::food_kind::fish: return "fish";
            case game::food_kind::bran: return "bran";
            case game::food_kind::fruit: return "fruit";
            case game::food_kind::milk: return "milk";
            case game::food_kind::drink: return "drink";
        }
        throw std::logic_error("Food without a name");
    }

    std::string effect_name(const game::meal_effect effect) {
        switch (effect) {
            case game::meal_effect::attack: return "attack";
            case game::meal_effect::defence: return "defence";
            case game::meal_effect::health: return "health";
            case game::meal_effect::stamina: return "stamina";
            case game::meal_effect::fire: return "fire";
            case game::meal_effect::water: return "water";
            case game::meal_effect::thunder: return "thunder";
            case game::meal_effect::dragon: return "dragon";
            case game::meal_effect::ice: return "ice";
        }
        throw std::logic_error("An effect without a name");
    }

    // the place of the next row of a table
    value place_in(const model::table& table) {
        return value::number(static_cast<long long>(table.rows.size()));
    }

    void add_shops(const game::vendors& sellers, unlocks& conditions, std::vector<model::table>& out) {
        model::table items = {"SHOP_ITEM", {"SHOP", "POSITION", "ITEM_ID", "PRICE", "UNLOCK_ID"}, {}};
        for (const game::shop_item& one : sellers.shops) {
            items.rows.push_back({value::text(shop_name(one.seller)), place_in(items), value::number(one.item_index), value::number(one.price), conditions.id_of(one.after)});
        }
        model::table offers = {"TRAVELLER_ITEM", {"OFFER", "POSITION", "ITEM_ID", "PRICE"}, {}};
        for (const game::offered_item& one : sellers.offers) {
            offers.rows.push_back({value::number(one.offer), place_in(offers), value::number(one.item_index), value::number(one.price)});
        }
        model::table gifts = {"GIFT", {"POSITION", "GIVER", "ITEM_ID", "AMOUNT", "UNLOCK_ID", "DEED", "DEED_NUMBER"}, {}};
        for (const game::gift& one : sellers.gifts) {
            gifts.rows.push_back({place_in(gifts), value::text(villager_name(one.giver)), value::number(one.item_index), value::number(one.amount), conditions.id_of(one.after), one.reason ? value::text(deed_name(one.reason->kind)) : value::null(),
                                  one.reason ? value::number(one.reason->number) : value::null()});
        }
        out.push_back(std::move(items));
        out.push_back(std::move(offers));
        out.push_back(std::move(gifts));
    }

    void add_farm(const game::vendors& sellers, unlocks& conditions, std::vector<model::table>& out) {
        model::table items = {"FARM_ITEM", {"PLACE", "LEVEL", "POSITION", "UNLOCK_ID", "ITEM_ID", "AMOUNT", "LEAST", "MOST"}, {}};
        for (const game::farm_item& one : sellers.farm) {
            items.rows.push_back({value::text(farm_name(one.place)), value::number(one.level), place_in(items), conditions.id_of(one.after), value::number(one.item_index), value::number(one.amount), value::real(one.least), value::real(one.most)});
        }
        out.push_back(std::move(items));
    }

    void add_travels(const game::vendors& sellers, std::vector<model::table>& out) {
        model::table places = {"TRENYA_PLACE", {"ID", "NAME"}, {}};
        for (const std::string& name : sellers.trenya_places) {
            places.rows.push_back({place_in(places), value::text(name)});
        }
        model::table items = {"TRENYA_ITEM", {"PLACE_ID", "COST", "ITEM_ID", "AMOUNT", "CHANCE"}, {}};
        for (const game::trenya_item& one : sellers.trenya) {
            items.rows.push_back({value::number(one.place), value::number(one.cost), value::number(one.item_index), value::number(one.amount), value::real(one.chance)});
        }
        out.push_back(std::move(places));
        out.push_back(std::move(items));
    }

    void add_veggie_elder(const game::vendors& sellers, std::vector<model::table>& out) {
        model::table trades = {"VEGGIE_TRADE", {"MAP_ID", "POSITION", "GIVEN_ID", "FIRST_ID", "SECOND_ID"}, {}};
        for (const game::veggie_trade& one : sellers.veggie_trades) {
            trades.rows.push_back({value::number(one.map), place_in(trades), value::number(one.given), value::number(one.first), value::number(one.second)});
        }
        model::table spots = {"VEGGIE_SPOT", {"MAP_ID", "POSITION", "AREA", "PICTURE_X", "PICTURE_Y"}, {}};
        for (const game::veggie_spot& one : sellers.veggie_spots) {
            spots.rows.push_back({value::number(one.map), place_in(spots), value::number(one.area), value::real(one.spot.x), value::real(one.spot.y)});
        }
        model::table gifts = {"VEGGIE_GIFT", {"POSITION", "ITEM_ID", "CHANCE"}, {}};
        for (const game::chance_item& one : sellers.veggie_gifts) {
            gifts.rows.push_back({place_in(gifts), value::number(one.item_index), value::number(one.chance)});
        }
        out.push_back(std::move(trades));
        out.push_back(std::move(spots));
        out.push_back(std::move(gifts));
    }

    void add_kitchen(const game::kitchen& cooks, std::vector<model::table>& out) {
        model::table ingredients = {"INGREDIENT", {"ID", "NAME", "KIND", "COOKS", "COOK_LEVEL"}, {}};
        for (const game::ingredient& one : cooks.ingredients) {
            ingredients.rows.push_back({place_in(ingredients), value::text(one.name), value::text(food_name(one.kind)), value::number(one.cooks), value::number(one.cook_level)});
        }
        model::table prices = {"MEAL_PRICE", {"COOKS", "PRICE"}, {}};
        for (const int price : cooks.prices) {
            prices.rows.push_back({value::number(static_cast<long long>(prices.rows.size()) + 1), value::number(price)});
        }
        model::table meals = {"MEAL", {"COOKS", "FIRST_KIND", "SECOND_KIND", "EFFECT", "VALUE"}, {}};
        for (const game::meal& one : cooks.meals) {
            meals.rows.push_back({value::number(one.cooks), value::text(food_name(one.first)), value::text(food_name(one.second)), value::text(effect_name(one.effect)), value::number(one.value)});
        }
        model::table skills = {"FELYNE_SKILL", {"ID", "NAME", "DESCRIPTION"}, {}};
        for (const game::felyne_skill& one : cooks.skills) {
            skills.rows.push_back({value::number(one.number), value::text(one.name), value::text(one.description)});
        }
        for (model::table* const one : {&ingredients, &prices, &meals, &skills}) {
            out.push_back(std::move(*one));
        }
    }

    // the conditions stand before what they are for
    void add_vendors(const game::vendors& sellers, std::vector<model::table>& out) {
        unlocks conditions;
        std::vector<model::table> rest;
        add_shops(sellers, conditions, rest);
        add_farm(sellers, conditions, rest);
        add_travels(sellers, rest);
        add_veggie_elder(sellers, rest);
        add_kitchen(sellers.cooks, rest);
        conditions.hand_over(out);
        for (model::table& one : rest) {
            out.push_back(std::move(one));
        }
    }

    void add_materials(const game::data& from_game, chance_lists& lists, std::vector<model::table>& out) {
        model::table carves = {"CARVE", {"CREATURE_ID", "RANK", "PLACE", "NUMBER", "TIMES", "LIST_ID"}, {}};
        for (const game::carve& one : from_game.carves) {
            carves.rows.push_back({value::number(one.kind), value::text(rank_name(one.rank)), value::text(place_name(one.place)), value::number(one.number), value::number(one.times), lists.id_of(one.list)});
        }
        model::table rewards = {"CREATURE_REWARD", {"CREATURE_ID", "RANK", "POSITION", "BREAK", "PART", "LIST_ID"}, {}};
        std::map<std::pair<int, game::guide_rank>, long long> positions;
        for (const game::creature_reward& one : from_game.creature_rewards) {
            const auto number = [](const std::optional<int>& what) { return what ? value::number(*what) : value::null(); };
            rewards.rows.push_back({value::number(one.kind), value::text(rank_name(one.rank)), value::number(positions[{one.kind, one.rank}]++), number(one.broken), number(one.part), lists.id_of(one.list)});
        }
        out.push_back(std::move(carves));
        out.push_back(std::move(rewards));
    }
}

std::vector<model::table> model::guide_tables(const game::data& from_game) {
    chance_lists lists;
    std::vector<table> rest;
    add_maps(from_game, rest);
    add_quests(from_game, lists, rest);
    add_creatures(from_game, rest);
    add_routes(from_game, rest);
    add_quest_monsters(from_game, rest);
    add_materials(from_game, lists, rest);
    add_points(from_game, lists, rest);
    add_vendors(from_game.sellers, rest);
    std::vector<table> out;
    lists.hand_over(out);
    for (table& one : rest) {
        out.push_back(std::move(one));
    }
    return out;
}

std::vector<model::table> model::walk_tables(const std::vector<game::creature_route>& routes) {
    table walks = {"ROUTE_WALK", {"ROUTE_ID", "RETURNS"}, {}};
    table steps = {"ROUTE_STEP", {"ROUTE_ID", "POSITION", "AREA"}, {}};
    table areas = {"ROUTE_AREA", {"ROUTE_ID", "AREA", "SHARE", "PICTURE_X", "PICTURE_Y"}, {}};
    table ways = {"ROUTE_WAY", {"ROUTE_ID", "FROM_AREA", "TO_AREA", "CHANCE"}, {}};
    table stops = {"ROUTE_STOP", {"ROUTE_ID", "STOP", "AREA"}, {}};
    table turns = {"ROUTE_TURN", {"ROUTE_ID", "FROM_STOP", "TO_STOP", "CHANCE"}, {}};
    for (std::size_t number = 0; number < routes.size(); number++) {
        const game::creature_route& route = routes[number];
        if (route.round.empty()) {
            continue;
        }
        const value id = value::number(static_cast<long long>(number) + 1);
        walks.rows.push_back({id, value::flag(route.returns)});
        long long position = 0;
        for (const int area : route.round) {
            steps.rows.push_back({id, value::number(position++), value::number(area)});
        }
        for (const game::route_area& one : route.areas) {
            areas.rows.push_back({id, value::number(one.area), value::real(one.share), value::real(one.spot.x), value::real(one.spot.y)});
        }
        for (const game::route_way& way : route.ways) {
            ways.rows.push_back({id, value::number(way.from), value::number(way.to), value::real(way.chance)});
        }
        for (std::size_t stop = 0; stop < route.chain.size(); stop++) {
            stops.rows.push_back({id, value::number(static_cast<long long>(stop)), value::number(route.chain[stop].area)});
            for (const game::route_turn& turn : route.chain[stop].turns) {
                turns.rows.push_back({id, value::number(static_cast<long long>(stop)), value::number(static_cast<long long>(turn.to)), value::real(turn.chance)});
            }
        }
    }
    return {std::move(walks), std::move(steps), std::move(areas), std::move(ways), std::move(stops), std::move(turns)};
}
