#include "reference_book.h"

#include <algorithm>
#include <array>
#include <format>
#include <optional>
#include <ranges>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>

#include "db/controller.h"
#include "named_value.h"

namespace {
    using user_data::ailment;
    using user_data::chance_row;
    using user_data::gain_way;
    using user_data::gather_way;
    using user_data::picture_spot;
    using user_data::source_way;
    using user_data::guide_rank;
    using user_data::hit_need;
    using user_data::quest_creature;
    using user_data::quest_route;
    using user_data::quest_giver;
    using user_data::quest_type;
    using user_data::reward_kind;
    using user_data::supply_row;

    constexpr int FRAMES_A_MINUTE = 30 * 60;

    guide_rank rank_named(const std::string& name) {
        using enum guide_rank;
        return user_data::named_value(std::to_array<std::pair<std::string_view, guide_rank>>({{"first", first}, {"low", low}, {"high", high}, {"g", g}, {"treasure", treasure}, {"training", training}}), name);
    }

    quest_giver giver_named(const std::string& name) {
        using enum quest_giver;
        return user_data::named_value(std::to_array<std::pair<std::string_view, quest_giver>>({{"village", village}, {"nekoht", nekoht}, {"guild", guild}, {"event", event}, {"challenge", challenge}, {"treasure", treasure}, {"training", training}}), name);
    }

    reward_kind kind_named(const std::string& name) {
        using enum reward_kind;
        return user_data::named_value(std::to_array<std::pair<std::string_view, reward_kind>>({{"main", main}, {"extra", extra}, {"slain", slain}, {"hunted", hunted}, {"minutes", minutes}, {"points", points}}), name);
    }

    ailment ailment_named(const std::string& name) {
        using enum ailment;
        return user_data::named_value(std::to_array<std::pair<std::string_view, ailment>>({{"poison", poison}, {"paralysis", paralysis}, {"sleep", sleep}, {"stun", stun}}), name);
    }

    gain_way place_named(const std::string& name) {
        using enum gain_way;
        return user_data::named_value(std::to_array<std::pair<std::string_view, gain_way>>({{"body", body}, {"tail", tail}, {"back", back}, {"feigned", feigned}, {"dropped", dropped}}), name);
    }

    quest_type type_named(const std::string& name) {
        using enum quest_type;
        return user_data::named_value(std::to_array<std::pair<std::string_view, quest_type>>({{"slaying", slaying}, {"gathering", gathering}, {"hunting", hunting}, {"special", special}, {"treasure", treasure}, {"epic", epic}}), name);
    }

    hit_need need_named(const std::string& name) {
        using enum hit_need;
        return user_data::named_value(std::to_array<std::pair<std::string_view, hit_need>>({{"cut", cut}, {"impact", impact}, {"fire", fire}, {"water", water}, {"thunder", thunder}, {"ice", ice}, {"dragon", dragon}}), name);
    }

    gather_way gathering_named(const std::string& name) {
        using enum gather_way;
        return user_data::named_value(std::to_array<std::pair<std::string_view, gather_way>>({{"gather", gather}, {"mine", mine}, {"bugs", bugs}}), name);
    }

    // width, height and pixels from this column on
    user_data::game_picture picture_in(const common::sqlite_statement& row, const int column, const std::string& of) {
        user_data::game_picture out(row.column_int(column), row.column_int(column + 1), row.column_blob(column + 2));
        if (out.get_width() < 1 || out.get_height() < 1 || out.get_pixels().size() != 4 * static_cast<std::size_t>(out.get_width()) * static_cast<std::size_t>(out.get_height())) {
            throw std::runtime_error(std::format("The picture of {} is damaged", of));
        }
        return out;
    }

    // from two columns beside each other
    picture_spot spot_in(const common::sqlite_statement& row, const int column) {
        return picture_spot(row.column_double(column), row.column_double(column + 1));
    }

    std::map<int, std::vector<chance_row>> chance_lists(const common::sqlite_database& database) {
        std::map<int, std::vector<chance_row>> out;
        common::sqlite_statement rows = database.prepare("SELECT LIST_ID, ITEM_ID, AMOUNT, CHANCE FROM CHANCE_LIST_ITEM ORDER BY LIST_ID, POSITION");
        while (rows.step()) {
            out[rows.column_int(0)].emplace_back(rows.column_int(1), rows.column_int(2), rows.column_int(3));
        }
        return out;
    }

    void add_creature(std::vector<quest_creature>& met, const int id, const int health, const int area, const std::optional<int> route) {
        const auto same = std::ranges::find_if(met, [&](const quest_creature& one) { return one.get_creature_id() == id && one.get_health() == health; });
        if (same == met.end()) {
            met.emplace_back(id, health, 1, std::set<int>{area}, route ? std::vector{quest_route(*route, {area})} : std::vector<quest_route>());
            return;
        }
        std::set<int> areas = same->get_areas();
        areas.insert(area);
        std::vector<quest_route> routes = same->get_routes();
        if (route) {
            const auto taken = std::ranges::find(routes, *route, &quest_route::get_id);
            std::set<int> starts = taken != routes.end() ? taken->get_areas() : std::set<int>();
            starts.insert(area);
            if (taken != routes.end()) {
                *taken = quest_route(*route, std::move(starts));
            }
            else {
                routes.emplace_back(*route, std::move(starts));
            }
        }
        *same = quest_creature(id, health, same->get_count() + 1, std::move(areas), std::move(routes));
    }

    // the box has a stack for every hunter
    void add_supply(std::vector<supply_row>& box, const supply_row& stack) {
        const auto same = std::ranges::find(box, stack.get_item_id(), &supply_row::get_item_id);
        if (same == box.end()) {
            box.push_back(stack);
        }
        else {
            *same = supply_row(stack.get_item_id(), same->get_amount() + stack.get_amount());
        }
    }
}

user_data::reference_book user_data::reference_book::load(const std::filesystem::path& file) {
    common::sqlite_database database = common::sqlite_database::open_read_only(file);
    // everything of one moment, the fights of a monster may be written meanwhile
    database.execute("BEGIN");
    db::controller::require_current_schema(database);
    reference_book out;
    out.load_items(database);
    out.load_quests(database);
    out.load_creatures(database);
    out.load_sleeps(database);
    out.load_routes(database);
    out.load_zones(database);
    out.load_card_pictures(database);
    out.vendors = vendor_book(database);
    out.add_quest_sources();
    out.add_creature_sources();
    out.add_zone_sources();
    out.add_vendor_sources();
    out.sort_sources();
    return out;
}

void user_data::reference_book::load_items(const common::sqlite_database& database) {
    common::sqlite_statement items = database.prepare("SELECT ID, RARITY, CARRY, PRICE, SELL_PRICE, POKKE_POINTS FROM ITEM");
    while (items.step()) {
        facts.emplace(items.column_int(0), item_facts(items.column_int(1), items.column_int(2), items.column_int(3), items.column_int(4), items.column_int(5)));
    }
}

void user_data::reference_book::load_quests(const common::sqlite_database& database) {
    const std::map<int, std::vector<chance_row>> lists = chance_lists(database);
    std::map<int, std::vector<quest_reward>> rewards;
    common::sqlite_statement paid = database.prepare("SELECT QUEST_ID, KIND, CONDITION, LIST_ID FROM QUEST_REWARD ORDER BY QUEST_ID, POSITION");
    while (paid.step()) {
        rewards[paid.column_int(0)].emplace_back(kind_named(paid.column_text(1)), paid.column_is_null(2) ? 0 : paid.column_int(2), lists.at(paid.column_int(3)));
    }
    std::map<int, std::vector<supply_row>> supplies;
    common::sqlite_statement box = database.prepare("SELECT QUEST_ID, ITEM_ID, AMOUNT FROM QUEST_SUPPLY ORDER BY QUEST_ID, POSITION");
    while (box.step()) {
        add_supply(supplies[box.column_int(0)], supply_row(box.column_int(1), box.column_int(2)));
    }
    std::map<int, std::vector<quest_creature>> met;
    common::sqlite_statement standing = database.prepare("SELECT M.QUEST_ID, M.CREATURE_ID, M.HEALTH, M.AREA, M.ROUTE_ID FROM QUEST_MONSTER M JOIN CREATURE C ON C.ID = M.CREATURE_ID ORDER BY M.QUEST_ID, C.LARGE DESC, M.POSITION");
    while (standing.step()) {
        add_creature(met[standing.column_int(0)], standing.column_int(1), standing.column_int(2), standing.column_int(3), standing.column_is_null(4) ? std::nullopt : std::optional(standing.column_int(4)));
    }
    std::map<int, std::vector<quest_target>> targets;
    common::sqlite_statement wanted = database.prepare("SELECT QUEST_ID, CREATURE_ID, COUNT FROM QUEST_TARGET ORDER BY QUEST_ID, POSITION");
    while (wanted.step()) {
        targets[wanted.column_int(0)].emplace_back(wanted.column_int(1), wanted.column_int(2));
    }
    std::map<int, std::vector<gather_change>> changes;
    common::sqlite_statement other = database.prepare("SELECT QUEST_ID, POINT_ID, LIST_ID FROM QUEST_GATHER ORDER BY QUEST_ID, POINT_ID");
    while (other.step()) {
        changes[other.column_int(0)].emplace_back(other.column_int(1), other.column_is_null(2) ? std::vector<chance_row>() : lists.at(other.column_int(2)));
    }
    common::sqlite_statement rows = database.prepare("SELECT ID, GIVER, RANK, STARS, NAME, GOAL, CLIENT, DESCRIPTION, FEE, REWARD, PENALTY, FRAMES, REQUIREMENT, MAP_ID, TYPE, CLEAR_BIT, FAILURE, MONSTERS FROM QUESTS");
    while (rows.step()) {
        const int id = rows.column_int(0);
        quests.emplace(id, quest_page(id, quest_sign(giver_named(rows.column_text(1)), rank_named(rows.column_text(2)), rows.column_int(3)), type_named(rows.column_text(14)),
                                      quest_texts(rows.column_text(4), rows.column_text(5), rows.column_text(16), rows.column_text(7), rows.column_text(17), rows.column_text(6)),
                                      quest_terms(rows.column_int(8), rows.column_int(9), rows.column_int(10), rows.column_int(11) / FRAMES_A_MINUTE, rows.column_is_null(12) ? "" : rows.column_text(12)),
                                      std::move(rewards[id]), std::move(supplies[id]), std::move(met[id]), std::move(targets[id]), rows.column_int(13), std::move(changes[id]),
                                      rows.column_is_null(15) ? std::nullopt : std::optional(rows.column_int(15))));
    }
}

void user_data::reference_book::load_creatures(const common::sqlite_database& database) {
    const std::map<int, std::vector<chance_row>> lists = chance_lists(database);
    std::map<int, std::vector<creature_part>> parts;
    common::sqlite_statement hit = database.prepare("SELECT CREATURE_ID, POSITION, CUT, IMPACT, SHOT, FIRE, WATER, ICE, THUNDER, DRAGON, STUN FROM CREATURE_PART ORDER BY CREATURE_ID, POSITION");
    while (hit.step()) {
        const auto percent = [&](const int column) { return hit.column_int(column); };
        parts[percent(0)].emplace_back(percent(1), target_part(percent(2), percent(3), percent(4), percent(5), percent(6), percent(7), percent(8), percent(9)).with_stun(percent(10)));
    }
    std::map<std::pair<int, int>, std::vector<hit_need>> needs;
    common::sqlite_statement needed = database.prepare("SELECT CREATURE_ID, POSITION, KIND FROM CREATURE_BREAK_NEED ORDER BY CREATURE_ID, POSITION");
    while (needed.step()) {
        needs[{needed.column_int(0), needed.column_int(1)}].push_back(need_named(needed.column_text(2)));
    }
    std::map<int, std::vector<creature_break>> breaks;
    common::sqlite_statement broken = database.prepare("SELECT CREATURE_ID, POSITION, PART, TIMES, BELOW, ALL_OF_THEM, FALLS_OFF FROM CREATURE_BREAK ORDER BY CREATURE_ID, POSITION");
    while (broken.step()) {
        std::vector<hit_need>& needs_of = needs[{broken.column_int(0), broken.column_int(1)}];
        std::ranges::sort(needs_of);
        breaks[broken.column_int(0)].emplace_back(broken.column_int(2), broken.column_int(3), std::move(needs_of), broken.column_is_null(4) ? std::nullopt : std::optional(broken.column_int(4)), broken.column_int(5) != 0, broken.column_int(6) != 0);
    }
    std::map<int, std::vector<creature_status>> statuses;
    common::sqlite_statement built = database.prepare("SELECT CREATURE_ID, STATUS, THRESHOLD, GROWTH, DRAIN, DRAIN_FRAMES FROM CREATURE_STATUS");
    while (built.step()) {
        statuses[built.column_int(0)].emplace_back(ailment_named(built.column_text(1)), built.column_int(2), built.column_int(3), built.column_int(4), built.column_int(5));
    }
    std::map<int, std::vector<creature_gain>> gains;
    common::sqlite_statement carved = database.prepare("SELECT CREATURE_ID, RANK, PLACE, TIMES, LIST_ID, NUMBER FROM CARVE ORDER BY CREATURE_ID, RANK, PLACE, NUMBER");
    while (carved.step()) {
        gains[carved.column_int(0)].emplace_back(place_named(carved.column_text(2)), rank_named(carved.column_text(1)), carved.column_int(3), std::nullopt, carved.column_int(5), lists.at(carved.column_int(4)));
    }
    common::sqlite_statement paid = database.prepare("SELECT CREATURE_ID, RANK, PART, LIST_ID, ROW_NUMBER() OVER (PARTITION BY CREATURE_ID, RANK, PART ORDER BY BREAK), COUNT(*) OVER (PARTITION BY CREATURE_ID, RANK, PART)"
                                                     " FROM CREATURE_REWARD ORDER BY CREATURE_ID, RANK, BREAK");
    while (paid.step()) {
        const bool captured = paid.column_is_null(2);
        gains[paid.column_int(0)].emplace_back(captured ? gain_way::capture : gain_way::broken_part, rank_named(paid.column_text(1)), 1, captured ? std::nullopt : std::optional(paid.column_int(2)),
                                               paid.column_int(5) > 1 ? paid.column_int(4) : 0, lists.at(paid.column_int(3)));
    }
    std::map<int, std::map<guide_rank, std::pair<int, int>>> healths;
    std::map<int, std::vector<int>> met_in;
    for (const auto& [id, page] : quests) {
        for (const quest_creature& one : page.get_creatures()) {
            const auto [range, added] = healths[one.get_creature_id()].emplace(page.get_sign().get_rank(), std::pair(one.get_health(), one.get_health()));
            range->second = {std::min(range->second.first, one.get_health()), std::max(range->second.second, one.get_health())};
            if (std::vector<int>& of_creature = met_in[one.get_creature_id()]; of_creature.empty() || of_creature.back() != id) {
                of_creature.push_back(id);
            }
        }
    }
    common::sqlite_statement rows = database.prepare("SELECT ID, NAME, ICON, LARGE, TYPE FROM CREATURE");
    while (rows.step()) {
        const int id = rows.column_int(0);
        std::ranges::sort(statuses[id], {}, &creature_status::get_kind);
        std::ranges::stable_sort(gains[id], {}, [](const creature_gain& one) { return std::pair(one.get_rank(), one.get_way()); });
        std::vector<health_range> ranges;
        for (const auto& [rank, health] : healths[id]) {
            ranges.emplace_back(rank, health.first, health.second);
        }
        std::ranges::stable_sort(met_in[id], {}, [this](const int quest) { return std::pair(quests.at(quest).get_sign().get_section(), quests.at(quest).get_sign().get_stars()); });
        creatures.emplace(id, creature_page(rows.column_text(1), rows.column_text(4), rows.column_int(2), rows.column_int(3) != 0, std::move(parts[id]), std::move(breaks[id]), std::move(statuses[id]), std::move(gains[id]), std::move(ranges), std::move(met_in[id])));
    }
}

std::set<int> user_data::reference_book::read_new_routes(const std::filesystem::path& file) {
    common::sqlite_database database = common::sqlite_database::open_read_only(file);
    database.execute("BEGIN");
    db::controller::require_current_schema(database);
    return load_routes(database);
}

void user_data::reference_book::load_sleeps(const common::sqlite_database& database) {
    common::sqlite_statement rows = database.prepare("SELECT ID, SLEEPS, NEST_AREA, NEST_X, NEST_Y FROM ROUTE");
    while (rows.step()) {
        sleeps.emplace(rows.column_int(0), route_sleep(rows.column_int(1) != 0, rows.column_is_null(2) ? std::nullopt : std::optional(route_nest(rows.column_int(2), spot_in(rows, 3)))));
    }
}

std::set<int> user_data::reference_book::load_routes(const common::sqlite_database& database) {
    std::map<int, std::vector<int>> rounds;
    common::sqlite_statement steps = database.prepare("SELECT ROUTE_ID, AREA FROM ROUTE_STEP ORDER BY ROUTE_ID, POSITION");
    while (steps.step()) {
        rounds[steps.column_int(0)].push_back(steps.column_int(1));
    }
    std::map<int, std::vector<route_stay>> stays;
    common::sqlite_statement areas = database.prepare("SELECT ROUTE_ID, AREA, SHARE, PICTURE_X, PICTURE_Y FROM ROUTE_AREA ORDER BY ROUTE_ID, SHARE DESC, AREA");
    while (areas.step()) {
        stays[areas.column_int(0)].emplace_back(areas.column_int(1), areas.column_double(2), spot_in(areas, 3));
    }
    std::map<int, std::vector<route_way>> ways;
    common::sqlite_statement moves = database.prepare("SELECT ROUTE_ID, FROM_AREA, TO_AREA, CHANCE FROM ROUTE_WAY ORDER BY ROUTE_ID, CHANCE DESC, FROM_AREA, TO_AREA");
    while (moves.step()) {
        ways[moves.column_int(0)].emplace_back(moves.column_int(1), moves.column_int(2), moves.column_double(3));
    }
    std::map<std::pair<int, int>, std::vector<route_turn>> turns;
    common::sqlite_statement turned = database.prepare("SELECT ROUTE_ID, FROM_STOP, TO_STOP, CHANCE FROM ROUTE_TURN ORDER BY ROUTE_ID, FROM_STOP, CHANCE DESC, TO_STOP");
    while (turned.step()) {
        turns[{turned.column_int(0), turned.column_int(1)}].emplace_back(static_cast<std::size_t>(turned.column_int(2)), turned.column_double(3));
    }
    std::map<int, std::vector<route_stop>> chains;
    common::sqlite_statement stops = database.prepare("SELECT ROUTE_ID, STOP, AREA FROM ROUTE_STOP ORDER BY ROUTE_ID, STOP");
    while (stops.step()) {
        chains[stops.column_int(0)].emplace_back(stops.column_int(2), std::move(turns[{stops.column_int(0), stops.column_int(1)}]));
    }
    std::set<int> out;
    common::sqlite_statement rows = database.prepare("SELECT W.ROUTE_ID, W.RETURNS, R.CREATURE_ID FROM ROUTE_WALK W JOIN ROUTE R ON R.ID = W.ROUTE_ID");
    while (rows.step()) {
        const int id = rows.column_int(0);
        if (routes.contains(id)) {
            continue;
        }
        out.insert(rows.column_int(2));
        routes.emplace(id, creature_route(std::move(rounds[id]), rows.column_int(1) != 0, std::move(stays[id]), std::move(ways[id]), std::move(chains[id]), sleeps.at(id)));
    }
    return out;
}

void user_data::reference_book::load_zones(const common::sqlite_database& database) {
    const std::map<int, std::vector<chance_row>> lists = chance_lists(database);
    std::map<int, std::map<int, std::optional<int>>> labels;
    common::sqlite_statement areas = database.prepare("SELECT MAP_ID, AREA, LABEL FROM MAP_AREA");
    while (areas.step()) {
        labels[areas.column_int(0)].emplace(areas.column_int(1), areas.column_is_null(2) ? std::nullopt : std::optional(areas.column_int(2)));
    }
    std::map<int, std::map<guide_rank, std::vector<chance_row>>> given;
    common::sqlite_statement usual = database.prepare("SELECT POINT_ID, RANK, LIST_ID FROM GATHER_LIST");
    while (usual.step()) {
        given[usual.column_int(0)].emplace(rank_named(usual.column_text(1)), lists.at(usual.column_int(2)));
    }
    std::map<int, std::vector<gather_point>> points;
    common::sqlite_statement places = database.prepare("SELECT ID, MAP_ID, AREA, KIND, X, Y FROM GATHER_POINT ORDER BY ID");
    while (places.step()) {
        const int id = places.column_int(0);
        points[places.column_int(1)].emplace_back(id, places.column_int(2), gathering_named(places.column_text(3)), spot_in(places, 4), std::move(given[id]));
    }
    std::map<int, std::vector<zone_creature>> met;
    // the quests put a monster of an area in the same place or near it
    common::sqlite_statement standing = database.prepare("SELECT Q.MAP_ID, M.CREATURE_ID, Q.RANK, M.AREA, M.PICTURE_X, M.PICTURE_Y, MIN(1000 * M.QUEST_ID + M.POSITION) FROM QUEST_MONSTER M JOIN QUESTS Q ON Q.ID = M.QUEST_ID"
                                                         " GROUP BY Q.MAP_ID, M.CREATURE_ID, Q.RANK, M.AREA ORDER BY Q.MAP_ID, M.CREATURE_ID, M.AREA, Q.RANK");
    while (standing.step()) {
        met[standing.column_int(0)].emplace_back(standing.column_int(1), rank_named(standing.column_text(2)), standing.column_int(3), spot_in(standing, 4));
    }
    std::map<int, std::vector<int>> quests_in;
    for (const auto& [id, page] : quests) {
        quests_in[page.get_zone_id()].push_back(id);
    }
    // the game has three of one name
    std::map<std::string, int> counts;
    common::sqlite_statement rows = database.prepare("SELECT M.ID, M.NAME, P.WIDTH, P.HEIGHT, P.PIXELS, COUNT(*) OVER (PARTITION BY M.NAME), M.SIGN FROM MAP M JOIN MAP_PICTURE P ON P.ID = M.PICTURE_ID ORDER BY M.ID");
    while (rows.step()) {
        const int id = rows.column_int(0);
        const std::string name = rows.column_text(1);
        std::ranges::stable_sort(quests_in[id], {}, [this](const int quest) { return std::pair(quests.at(quest).get_sign().get_section(), quests.at(quest).get_sign().get_stars()); });
        game_picture picture = picture_in(rows, 2, std::format("map {}", id));
        zones.emplace(id, zone_page(rows.column_int(5) > 1 ? std::format("{} {}", name, ++counts[name]) : name, std::move(picture), std::format("zone_{}", rows.column_int(6)), std::move(labels[id]),
                                    std::move(points[id]), std::move(met[id]), std::move(quests_in[id])));
    }
}

void user_data::reference_book::load_card_pictures(const common::sqlite_database& database) {
    common::sqlite_statement rows = database.prepare("SELECT NAME, WIDTH, HEIGHT, PIXELS FROM CARD_PICTURE");
    while (rows.step()) {
        const std::string name = rows.column_text(0);
        card_pictures.emplace(name, picture_in(rows, 1, name));
    }
}

void user_data::reference_book::add_quest_sources() {
    for (const auto& [id, page] : quests) {
        const reference_subject from(reference_kind::quest, id);
        const guide_rank rank = page.get_sign().get_rank();
        for (std::size_t number = 0; number < page.get_rewards().size(); number++) {
            for (const chance_row& row : page.get_rewards().at(number).get_rows()) {
                sources[row.get_item_id()].emplace_back(source_way::reward, from, rank, row.get_amount(), row.get_chance(), static_cast<int>(number));
            }
        }
        for (const supply_row& supply : page.get_supplies()) {
            sources[supply.get_item_id()].emplace_back(source_way::supply, from, rank, supply.get_amount(), std::nullopt, 0);
        }
    }
}

void user_data::reference_book::add_creature_sources() {
    for (const auto& [id, page] : creatures) {
        for (std::size_t number = 0; number < page.get_gains().size(); number++) {
            const creature_gain& gain = page.get_gains().at(number);
            // a hunter keeps nothing of these
            if (gain.get_rank() == guide_rank::treasure || gain.get_rank() == guide_rank::training) {
                for (const chance_row& row : gain.get_rows()) {
                    lent.insert(row.get_item_id());
                }
                continue;
            }
            const source_way way = gain.get_way() == gain_way::capture ? source_way::capture : gain.get_way() == gain_way::broken_part ? source_way::broken_part : source_way::carve;
            for (const chance_row& row : gain.get_rows()) {
                sources[row.get_item_id()].emplace_back(way, subject_of_creature(id), gain.get_rank(), row.get_amount(), row.get_chance(), static_cast<int>(number));
            }
        }
    }
}

void user_data::reference_book::add_zone_sources() {
    for (const auto& [id, page] : zones) {
        const auto by_item = [&page](const guide_rank rank) {
            std::map<std::pair<int, gather_way>, std::vector<gather_share>> out;
            for (const gather_share& one : page.shares_in(rank)) {
                out[{one.get_item_id(), one.get_way()}].push_back(one);
            }
            return out;
        };
        const auto low = by_item(guide_rank::low);
        for (const guide_rank rank : {guide_rank::treasure, guide_rank::training}) {
            for (const gather_share& one : page.shares_in(rank)) {
                lent.insert(one.get_item_id());
            }
        }
        // a hunter keeps nothing of a treasure hunt and of the training
        for (const guide_rank rank : {guide_rank::first, guide_rank::low, guide_rank::high, guide_rank::g}) {
            for (const auto& [key, shares] : by_item(rank)) {
                // the first quests of the guild mostly give what the low rank does
                if (const auto same = low.find(key); rank == guide_rank::first && same != low.end() && same->second == shares) {
                    continue;
                }
                sources[key.first].emplace_back(way_of(key.second), reference_subject(reference_kind::zone, id), rank, 1, std::nullopt, 0);
            }
        }
    }
}

void user_data::reference_book::add_vendor_sources() {
    const auto from = [](const vendor seller) { return reference_subject(reference_kind::vendor, static_cast<int>(seller)); };
    for (const vendor seller : VENDORS) {
        const source_way way = seller == vendor::points ? source_way::points : source_way::shop;
        for (int number = 0; const shop_row& row : vendors.sold_by(seller)) {
            sources[row.get_item_id()].emplace_back(way, from(seller), std::nullopt, 0, std::nullopt, number++);
        }
    }
    for (int number = 0; const offer_row& row : vendors.get_offers()) {
        sources[row.get_item_id()].emplace_back(source_way::offer, from(vendor::traveller), std::nullopt, 0, std::nullopt, number++);
    }
    std::set<std::tuple<int, int, int>> brought;
    for (int place = 0; place < static_cast<int>(vendors.get_trenya_places().size()); place++) {
        for (const int cost : vendors.trenya_costs()) {
            for (const trenya_row& row : vendors.brought_from(place, cost)) {
                // the costs are in one row
                if (brought.emplace(row.get_item_id(), place, row.get_amount()).second) {
                    sources[row.get_item_id()].emplace_back(source_way::trenya, from(vendor::trenya), std::nullopt, row.get_amount(), std::nullopt, place);
                }
            }
        }
    }
    for (const farm_place place : FARM_PLACES) {
        for (const farm_row& row : vendors.farm_gives(place, vendors.get_farm_stages().size())) {
            sources[row.get_item_id()].emplace_back(source_way::farm, from(vendor::farm), std::nullopt, row.get_amount(), std::nullopt, static_cast<int>(place));
        }
    }
    for (int number = 0; const gift_row& row : vendors.get_gifts()) {
        sources[row.get_item_id()].emplace_back(source_way::gift, from(vendor::gifts), std::nullopt, row.get_amount(), std::nullopt, number++);
    }
    for (const auto& [zone, trades] : vendors.get_veggie_trades()) {
        std::set<int> traded;
        for (const veggie_trade& trade : trades) {
            traded.insert({trade.get_first_id(), trade.get_second_id()});
        }
        for (const int item : traded) {
            sources[item].emplace_back(source_way::veggie_trade, reference_subject(reference_kind::zone, zone), std::nullopt, 1, std::nullopt, 0);
        }
        for (const chance_row& gift : vendors.get_veggie_gifts()) {
            sources[gift.get_item_id()].emplace_back(source_way::veggie_gift, reference_subject(reference_kind::zone, zone), std::nullopt, gift.get_amount(), gift.get_chance(), 0);
        }
    }
}

void user_data::reference_book::sort_sources() {
    const auto place = [this](const material_source& one) { return std::tuple(one.get_way(), one.get_rank(), name_of(one.get_from()), one.get_from().get_id(), one.get_detail(), one.get_amount()); };
    for (std::vector<material_source>& all : sources | std::views::values) {
        std::ranges::stable_sort(all, {}, place);
    }
}

std::string user_data::reference_book::name_of(const reference_subject& subject) const {
    if (subject.get_kind() == reference_kind::vendor) {
        return std::string(vendor_name(static_cast<vendor>(subject.get_id())));
    }
    if (subject.get_kind() == reference_kind::zone) {
        return zones.at(subject.get_id()).get_name();
    }
    return subject.get_kind() == reference_kind::quest ? quests.at(subject.get_id()).get_texts().get_name() : creatures.at(subject.get_id()).get_name();
}

user_data::reference_subject user_data::reference_book::subject_of_creature(const int id) const {
    return {creatures.at(id).is_large() ? reference_kind::large_monster : reference_kind::small_monster, id};
}

const user_data::creature_page& user_data::reference_book::creature(const int id) const {
    return creatures.at(id);
}

const user_data::quest_page& user_data::reference_book::quest(const int id) const {
    return quests.at(id);
}

const user_data::zone_page& user_data::reference_book::zone(const int id) const {
    return zones.at(id);
}

const user_data::route_sleep& user_data::reference_book::sleep_of(const int route_id) const {
    return sleeps.at(route_id);
}

const user_data::creature_route* user_data::reference_book::route(const int id) const {
    const auto found = routes.find(id);
    return found != routes.end() ? &found->second : nullptr;
}

std::vector<user_data::zone_route> user_data::reference_book::routes_of(const int creature_id, const int zone_id, const rank_filter filter) const {
    struct found_route {
        const creature_route* route;
        const route_sleep* sleep;
        std::set<int> ids;
        std::set<int> areas;
        std::set<guide_rank> ranks;
        int quests = 0;
    };
    std::vector<found_route> found;
    for (const int number : zone(zone_id).get_quests()) {
        const quest_page& page = quest(number);
        const guide_rank rank = page.get_sign().get_rank();
        if (!shows(filter, rank)) {
            continue;
        }
        for (const quest_creature& one : page.get_creatures()) {
            if (one.get_creature_id() != creature_id) {
                continue;
            }
            for (const quest_route& taken : one.get_routes()) {
                const creature_route* const way = route(taken.get_id());
                const route_sleep& sleep = sleep_of(taken.get_id());
                const auto same = std::ranges::find_if(found, [way, &sleep](const found_route& other) { return way == nullptr || other.route == nullptr ? way == other.route && other.sleep->looks_like(sleep) : other.route->looks_like(*way); });
                found_route& counted = same != found.end() ? *same : found.emplace_back(way, &sleep);
                counted.ids.insert(taken.get_id());
                counted.areas.insert_range(taken.get_areas());
                counted.ranks.insert(usual_rank(rank));
                counted.quests++;
            }
        }
    }
    std::ranges::stable_sort(found, std::ranges::greater{}, [](const found_route& one) { return std::pair(one.route != nullptr, one.quests); });
    return found | std::views::transform([](const found_route& one) { return zone_route(one.route, *one.sleep, one.ids, one.areas, one.ranks); }) | std::ranges::to<std::vector>();
}

const user_data::item_facts& user_data::reference_book::facts_of(const int item_id) const {
    return facts.at(item_id);
}

bool user_data::reference_book::is_only_lent(const int item_id) const {
    return lent.contains(item_id) && !sources.contains(item_id);
}

const std::vector<user_data::material_source>& user_data::reference_book::sources_of(const int item_id) const {
    static const std::vector<material_source> none;
    const auto found = sources.find(item_id);
    return found != sources.end() ? found->second : none;
}
