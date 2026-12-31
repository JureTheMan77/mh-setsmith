#include "zone_page.h"

#include <algorithm>
#include <climits>
#include <stdexcept>
#include <tuple>
#include <utility>

namespace {
    using user_data::chance_row;
    using user_data::gather_point;
    using user_data::gather_share;

    void add_shares(std::vector<gather_share>& to, const gather_point& point, const std::vector<chance_row>& rows) {
        // a list may have an item twice
        std::map<int, int> chances;
        for (const chance_row& row : rows) {
            chances[row.get_item_id()] += row.get_chance();
        }
        for (const auto& [item, chance] : chances) {
            const auto same = std::ranges::find_if(to, [&](const gather_share& one) { return one.get_area() == point.get_area() && one.get_way() == point.get_way() && one.get_item_id() == item; });
            if (same == to.end()) {
                to.emplace_back(point.get_area(), point.get_way(), item, chance, chance);
            }
            else {
                *same = same->with(chance);
            }
        }
    }
}

user_data::zone_page::zone_page(std::string name, game_picture picture, std::string card_sign, std::map<int, std::optional<int>> labels, std::vector<gather_point> points, std::vector<zone_creature> creatures, std::vector<int> quests)
    : name(std::move(name)), picture(std::move(picture)), card_sign(std::move(card_sign)), labels(std::move(labels)), points(std::move(points)), creatures(std::move(creatures)), quests(std::move(quests)) {
}

std::optional<int> user_data::zone_page::label_of(const int area) const {
    const auto found = labels.find(area);
    return found != labels.end() ? found->second : std::nullopt;
}

const user_data::gather_point& user_data::zone_page::point(const int id) const {
    const auto found = std::ranges::find(points, id, &gather_point::get_id);
    if (found == points.end()) {
        throw std::out_of_range("The zone " + name + " has no point " + std::to_string(id));
    }
    return *found;
}

std::vector<gather_share> user_data::zone_page::in_order(std::vector<gather_share> shares) const {
    std::ranges::sort(shares, {}, [this](const gather_share& one) { return std::tuple(label_of(one.get_area()).value_or(INT_MAX), one.get_area(), one.get_way(), -one.get_most(), one.get_item_id()); });
    return shares;
}

std::vector<gather_share> user_data::zone_page::shares_in(const guide_rank rank) const {
    std::vector<gather_share> out;
    for (const gather_point& one : points) {
        if (const auto list = one.get_lists().find(rank); list != one.get_lists().end()) {
            add_shares(out, one, list->second);
        }
    }
    return in_order(std::move(out));
}

std::vector<gather_share> user_data::zone_page::shares_of(const std::vector<gather_change>& changes) const {
    std::vector<gather_share> out;
    for (const gather_change& change : changes) {
        add_shares(out, point(change.get_point_id()), change.get_rows());
    }
    return in_order(std::move(out));
}
