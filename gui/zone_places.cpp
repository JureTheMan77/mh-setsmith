#include "zone_places.h"

#include <algorithm>
#include <array>
#include <climits>
#include <iterator>
#include <ranges>
#include <set>
#include <string>
#include <utility>

#include <QStringList>

#include "rank_words.h"
#include "reference_thing.h"
#include "source_words.h"
#include "thing_look.h"
#include "zone_words.h"

using namespace Qt::Literals::StringLiterals;

namespace {
    using user_data::gather_way;
    using user_data::guide_rank;

    constexpr std::array RANKS{guide_rank::first, guide_rank::low, guide_rank::high, guide_rank::g, guide_rank::treasure, guide_rank::training};

    // the item whose icon the elder has
    const std::string ELDER_ITEM = "VeggieElderTcket";

    // the item that stands for the way
    const std::string& tool_of(const gather_way way) {
        static const std::string herb = "Herb";
        static const std::string pickaxe = "Iron Pickaxe";
        static const std::string net = "Bugnet";
        return way == gather_way::gather ? herb : way == gather_way::mine ? pickaxe : net;
    }
}

zone_places::zone_places(std::shared_ptr<const reference_data> data_arg, const int zone_id, std::vector<guide_rank> shown_arg, std::vector<user_data::reference_subject> sought)
    : data(std::move(data_arg)), zone_id(zone_id), zone(&data->get_book().zone(zone_id)), shown(std::move(shown_arg)), sought(std::move(sought)) {
    for (const guide_rank rank : shown) {
        const std::vector<user_data::gather_share> shares = zone->shares_in(rank);
        // the first quests of the guild mostly give what the low rank does
        const bool told = rank == guide_rank::first && std::ranges::contains(shown, guide_rank::low) && shares == zone->shares_in(guide_rank::low);
        if (!shares.empty() && !told) {
            ranks.push_back(rank);
        }
    }
}

std::vector<guide_rank> zone_places::ranks_of(const user_data::rank_filter filter) {
    std::vector<guide_rank> out;
    std::ranges::copy_if(RANKS, std::back_inserter(out), [filter](const guide_rank rank) { return user_data::shows(filter, rank); });
    return out;
}

std::vector<guide_rank> zone_places::ranks_of_item(const user_data::reference_book& book, const int item, const user_data::rank_filter filter) {
    std::vector<guide_rank> out = ranks_of(filter);
    if (!book.is_only_lent(item)) {
        std::erase_if(out, [](const guide_rank rank) { return rank == guide_rank::treasure || rank == guide_rank::training; });
    }
    return out;
}

std::vector<const user_data::zone_creature*> zone_places::creatures(const bool large) const {
    std::vector<const user_data::zone_creature*> out;
    for (const user_data::zone_creature& one : zone->get_creatures()) {
        if (std::ranges::contains(shown, one.get_rank()) && data->get_book().creature(one.get_creature_id()).is_large() == large) {
            out.push_back(&one);
        }
    }
    return out;
}

std::vector<map_mark> zone_places::marks() const {
    std::vector<map_mark> out;
    // first, the points near him move aside
    const auto& elders = data->get_book().get_vendors().get_veggie_spots();
    if (const auto places = elders.find(zone_id); places != elders.end()) {
        const int ticket = data->get_game().find_item(ELDER_ITEM).value_or(0);
        const sheet_part where({}, {sheet_line(std::nullopt, zone_words::area_name(*zone, places->second.front().get_area())), sheet_line(std::nullopt, qtTrId("zone.one-of-places"))});
        for (int number = 0; const user_data::veggie_spot& one : places->second) {
            out.push_back({map_layer::veggie_elder, number++, one.get_area(), {one.get_spot().get_x(), one.get_spot().get_y()}, thing_look(data->get_game(), data->get_icons(), ticket),
                           shown_sheet({sheet_line(ticket, qtTrId("zone.veggie-elder"))}, {where})});
        }
    }
    for (const user_data::gather_point& point : zone->get_points()) {
        if (std::ranges::none_of(point.get_lists() | std::views::keys, [this](const guide_rank rank) { return std::ranges::contains(shown, rank); })) {
            continue;
        }
        const int tool = data->get_game().find_item(tool_of(point.get_way())).value_or(0);
        out.push_back({map_layer::gathering, point.get_id(), point.get_area(), {point.get_spot().get_x(), point.get_spot().get_y()}, thing_look(data->get_game(), data->get_icons(), tool), sheet_of(point, tool)});
    }
    for (const bool large : {true, false}) {
        std::set<std::pair<int, int>> seen;
        for (const user_data::zone_creature* one : creatures(large)) {
            // the ranks have it in the same place or near it
            const user_data::picture_spot& spot = one->get_spot();
            if (!is_on_picture(*zone, *one) || !seen.emplace(one->get_creature_id(), one->get_area()).second) {
                continue;
            }
            const thing_look look = look_of(*data, data->get_book().subject_of_creature(one->get_creature_id()));
            out.push_back({large ? map_layer::large_monsters : map_layer::small_monsters, one->get_creature_id(), one->get_area(), {spot.get_x(), spot.get_y()}, look,
                           shown_sheet({sheet_line(std::nullopt, look.get_name())}, {sheet_part({}, {sheet_line(std::nullopt, qtTrId("zone.starts-in").arg(zone_words::area_name(*zone, one->get_area())))})})});
        }
    }
    return out;
}

QRectF zone_places::secret_place() const {
    QRectF out;
    const auto widen = [&](const int area, const user_data::picture_spot& spot) {
        if (!zone->label_of(area)) {
            // united leaves out a place without a size
            out = out.united(QRectF(spot.get_x() - 1, spot.get_y() - 1, 2, 2));
        }
    };
    for (const user_data::gather_point& point : zone->get_points()) {
        widen(point.get_area(), point.get_spot());
    }
    for (const user_data::zone_creature& one : zone->get_creatures()) {
        widen(one.get_area(), one.get_spot());
    }
    return out;
}

std::optional<int> zone_places::item_of(const user_data::reference_subject& subject) {
    const std::optional<shown_thing> thing = thing_of(subject);
    const int* item = thing ? std::get_if<int>(&*thing) : nullptr;
    return item != nullptr ? std::optional(*item) : std::nullopt;
}

shown_sheet zone_places::sheet_of(const user_data::gather_point& point, const int tool) const {
    std::vector<sheet_part> parts;
    std::vector<guide_rank> told;
    for (const guide_rank rank : ranks) {
        const auto list = point.get_lists().find(rank);
        if (list == point.get_lists().end() || std::ranges::contains(told, rank)) {
            continue;
        }
        QStringList names;
        for (const guide_rank other : ranks) {
            if (const auto same = point.get_lists().find(other); same != point.get_lists().end() && same->second == list->second) {
                names << rank_words::rank_name(other);
                told.push_back(other);
            }
        }
        std::vector<sheet_line> lines;
        for (const user_data::chance_row& row : list->second) {
            const int item = row.get_item_id();
            lines.emplace_back(item, QString::fromStdString(data->get_game().get_item_names().at(item)), source_words::chance(row.get_chance()), std::ranges::contains(sought, std::optional(item), &item_of) ? sheet_tone::good : sheet_tone::plain);
        }
        parts.emplace_back(names.join(u", "_s), std::move(lines));
    }
    return {{sheet_line(tool, zone_words::area_name(*zone, point.get_area()) + u", "_s + zone_words::way_name(point.get_way()))}, std::move(parts)};
}

std::map<int, int> zone_places::trades_for(const int item) const {
    using user_data::vendor_book;
    const vendor_book& vendors = data->get_book().get_vendors();
    std::map<int, int> out;
    const auto trades = vendors.get_veggie_trades().find(zone_id);
    if (trades == vendors.get_veggie_trades().end()) {
        return out;
    }
    for (const user_data::veggie_trade& trade : trades->second) {
        const int chance = (trade.get_first_id() == item ? 100 - vendor_book::SECOND_CHANCE : 0) + (trade.get_second_id() == item ? vendor_book::SECOND_CHANCE : 0);
        if (chance > 0) {
            // his list has everything he takes once
            out.emplace(trade.get_given_id(), chance);
        }
    }
    for (const user_data::chance_row& gift : vendors.get_veggie_gifts()) {
        if (gift.get_item_id() == item) {
            out[0] += gift.get_chance();
        }
    }
    return out;
}

bool zone_places::is_on_picture(const user_data::zone_page& zone, const user_data::zone_creature& one) {
    return QRectF(0, 0, zone.get_picture().get_width(), zone.get_picture().get_height()).contains(QPointF(one.get_spot().get_x(), one.get_spot().get_y()));
}

bool zone_places::gives(const user_data::zone_creature& one, const int item) const {
    return std::ranges::contains(shown, one.get_rank()) && std::ranges::any_of(data->get_book().creature(one.get_creature_id()).get_gains(), [&](const user_data::creature_gain& gain) {
        return gain.get_rank() == one.get_rank() && std::ranges::contains(gain.get_rows(), item, &user_data::chance_row::get_item_id);
    });
}

std::set<int> zone_places::given_by_monsters() const {
    std::set<std::pair<int, guide_rank>> met;
    for (const user_data::zone_creature& one : zone->get_creatures()) {
        if (std::ranges::contains(shown, one.get_rank()) && is_on_picture(*zone, one)) {
            met.emplace(one.get_creature_id(), one.get_rank());
        }
    }
    std::set<int> out;
    for (const auto& [creature, rank] : met) {
        for (const user_data::creature_gain& gain : data->get_book().creature(creature).get_gains()) {
            if (gain.get_rank() == rank) {
                std::ranges::copy(gain.get_rows() | std::views::transform(&user_data::chance_row::get_item_id), std::inserter(out, out.end()));
            }
        }
    }
    return out;
}

bool zone_places::has(const int item) const {
    return std::ranges::any_of(zone->get_points(), [&](const user_data::gather_point& point) { return std::ranges::any_of(ranks, [&](const guide_rank rank) { return point.chance_of(item, rank) > 0; }); })
        || std::ranges::any_of(zone->get_creatures(), [&](const user_data::zone_creature& one) { return is_on_picture(*zone, one) && gives(one, item); });
}

std::vector<guide_rank> zone_places::ranks_at(const map_mark& mark, const user_data::reference_subject& subject) const {
    std::vector<guide_rank> out;
    const std::optional<int> item = item_of(subject);
    const bool is_monster = mark.layer == map_layer::large_monsters || mark.layer == map_layer::small_monsters;
    if (!is_monster || (!item && data->get_book().subject_of_creature(mark.id) != subject)) {
        return out;
    }
    std::set<guide_rank> stands;
    for (const user_data::zone_creature& one : zone->get_creatures()) {
        if (one.get_creature_id() == mark.id && one.get_area() == mark.area && std::ranges::contains(shown, one.get_rank()) && (!item || gives(one, *item))) {
            stands.insert(user_data::usual_rank(one.get_rank()));
        }
    }
    std::ranges::copy(stands, std::back_inserter(out));
    return out;
}

bool zone_places::is_at(const map_mark& mark, const user_data::reference_subject& subject) const {
    const std::optional<int> item = item_of(subject);
    switch (mark.layer) {
        case map_layer::gathering: return item && std::ranges::any_of(ranks, [&](const guide_rank rank) { return zone->point(mark.id).chance_of(*item, rank) > 0; });
        case map_layer::veggie_elder: return item && !trades_for(*item).empty();
        case map_layer::large_monsters:
        case map_layer::small_monsters: return !ranks_at(mark, subject).empty();
    }
    return false;
}

std::vector<std::size_t> zone_places::places_of(const std::vector<map_mark>& all, const std::vector<user_data::reference_subject>& things) const {
    std::vector<std::size_t> out;
    for (std::size_t number = 0; number < all.size(); number++) {
        if (std::ranges::any_of(things, [&](const user_data::reference_subject& one) { return is_at(all[number], one); })) {
            out.push_back(number);
        }
    }
    // the elder after the points, the secret area after the others
    std::ranges::stable_sort(out, {}, [&](const std::size_t number) { return std::pair(all[number].layer == map_layer::veggie_elder, zone->label_of(all[number].area).value_or(INT_MAX)); });
    return out;
}
