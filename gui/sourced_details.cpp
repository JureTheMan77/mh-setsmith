#include "sourced_details.h"

#include <algorithm>
#include <optional>
#include <ranges>
#include <set>
#include <utility>

#include <QLocale>
#include <QVBoxLayout>

#include "cost_text.h"
#include "creature_words.h"
#include "link_table.h"
#include "rank_words.h"
#include "reference_thing.h"
#include "source_words.h"
#include "vendor_words.h"
#include "zone_words.h"

using namespace Qt::Literals::StringLiterals;

namespace {
    using user_data::reference_subject;
}

void sourced_details::add_sources(const int item, const user_data::rank_filter filter) {
    const std::vector<user_data::material_source>& all = get_data().get_book().sources_of(item);
    std::vector<const user_data::material_source*> shown;
    for (const user_data::material_source& one : all) {
        if (user_data::shows(filter, one.get_rank())) {
            shown.push_back(&one);
        }
    }
    const QString heading = shown.empty() ? qtTrId("source.heading") : qtTrId("reference.hits").arg(qtTrId("source.heading")).arg(shown.size());
    add_heading(rows(), heading);
    add_text_line(heading);
    if (shown.empty()) {
        const QString none = !all.empty() ? qtTrId("reference.none-in-rank") : get_data().get_book().is_only_lent(item) ? qtTrId("source.only-lent") : qtTrId("source.none");
        rows()->addWidget(quiet(none));
        add_text_line(none);
        return;
    }
    link_table* table = nullptr;
    const auto finish = [&] {
        if (table != nullptr) {
            table->finish();
            rows()->addWidget(table);
        }
    };
    std::optional<user_data::source_way> way;
    for (const user_data::material_source* one : shown) {
        // the vendors have longer notes, they have columns of their own
        if (const bool of_vendors = one->get_way() >= user_data::source_way::shop; table == nullptr || (of_vendors && *way < user_data::source_way::shop)) {
            finish();
            if (table != nullptr) {
                rows()->addSpacing(ROW_GAP);
            }
            table = new_table(5);
            if (of_vendors) {
                table->set_condition(1);
            }
            else {
                // the areas and the like, the name, the rank
                table->set_giving({{2, 0}, {0, link_table::LEAST_NAME}, {1, link_table::LEAST_NAME}});
            }
        }
        if (way != one->get_way()) {
            way = one->get_way();
            const auto count = std::ranges::count(shown, *way, &user_data::material_source::get_way);
            add_table_heading(table, qtTrId("reference.hits").arg(source_words::way_name(*way)).arg(count));
        }
        const source_line told = line_of(item, *one);
        add_table_row(table, {table_cell::link(told.name, one->get_from()), told.notes.front().when, told.notes.front().where,
                              table_cell::number(one->get_amount() > 0 ? source_words::amount(one->get_amount()) : QString()), table_cell::number(told.chance)});
        for (const condition_line& more : told.notes | std::views::drop(1)) {
            add_table_row(table, {table_cell::quiet({}), more.when, more.where, table_cell::quiet({}), table_cell::quiet({})});
        }
    }
    finish();
}

sourced_details::source_line sourced_details::line_of(const int item, const user_data::material_source& source) const {
    const user_data::reference_book& book = get_data().get_book();
    const int id = source.get_from().get_id();
    if (source.get_way() >= user_data::source_way::shop) {
        return vendor_line_of(item, source);
    }
    const auto line = [](const QString& name, const QString& place, const QString& note, const QString& chance) { return source_line{name, {{table_cell::quiet(place), table_cell::quiet(note)}}, chance}; };
    if (source.get_from().get_kind() == user_data::reference_kind::zone) {
        const user_data::zone_page& zone = book.zone(id);
        std::set<int> areas;
        std::optional<user_data::gather_share> all;
        for (const user_data::gather_share& one : zone.shares_in(*source.get_rank())) {
            if (one.get_item_id() == item && user_data::way_of(one.get_way()) == source.get_way()) {
                areas.insert(one.get_area());
                all = all ? all->with(one.get_least()).with(one.get_most()) : one;
            }
        }
        return line(QString::fromStdString(zone.get_name()), rank_words::rank_name(*source.get_rank()), zone_words::areas(zone, areas), all ? zone_words::chance(*all) : QString());
    }
    const QString chance = source.get_chance() ? source_words::chance(*source.get_chance()) : QString();
    const auto detail = static_cast<std::size_t>(source.get_detail());
    if (source.get_from().get_kind() == user_data::reference_kind::quest) {
        const user_data::quest_page& quest = book.quest(id);
        const QString name = QString::fromStdString(quest.get_texts().get_name());
        if (source.get_way() != user_data::source_way::reward) {
            return line(name, rank_words::place(quest.get_sign()), {}, chance);
        }
        const user_data::quest_reward& reward = quest.get_rewards().at(detail);
        return line(name, rank_words::place(quest.get_sign()), source_words::reward_note(reward), source_words::chance(reward, {item, source.get_amount(), source.get_chance().value()}));
    }
    const user_data::creature_page& creature = book.creature(id);
    return line(QString::fromStdString(creature.get_name()), source.get_rank() ? rank_words::rank_name(*source.get_rank()) : QString(), creature_words::gain_note(id, creature, creature.get_gains().at(detail)), chance);
}

sourced_details::source_line sourced_details::vendor_line_of(const int item, const user_data::material_source& source) const {
    using user_data::source_way;
    const user_data::reference_book& book = get_data().get_book();
    const user_data::vendor_book& vendors = book.get_vendors();
    const reference_subject& from = source.get_from();
    const QString name = from.get_kind() == user_data::reference_kind::zone ? QString::fromStdString(book.zone(from.get_id()).get_name()) : look_of(get_data(), from).get_name();
    const auto detail = static_cast<std::size_t>(source.get_detail());
    std::optional<std::pair<double, double>> range;
    const auto widen = [&range](const double least, const double most) { range = range ? std::pair(std::min(range->first, least), std::max(range->second, most)) : std::pair(least, most); };
    const auto line = [&](const QString& place, const QString& note = {}) { return source_line{name, {{table_cell::quiet(place), table_cell::quiet(note)}}, range ? vendor_words::chance(range->first, range->second) : QString()}; };
    const auto where_elder_is = [&] { return table_cell::quiet(zone_words::area_name(book.zone(from.get_id()), vendors.get_veggie_spots().at(from.get_id()).front().get_area())); };
    switch (source.get_way()) {
        case source_way::shop:
        case source_way::points: {
            const user_data::shop_row& row = vendors.sold_by(static_cast<user_data::vendor>(from.get_id())).at(detail);
            const QString price = source.get_way() == source_way::points ? vendor_words::points(row.get_price()) : money_text(static_cast<std::uint64_t>(row.get_price()));
            return {name, vendor_words::conditions(book, row.get_after()), price};
        }
        case source_way::offer: {
            const user_data::offer_row& row = vendors.get_offers().at(detail);
            // with and without the downloaded extras
            widen(row.chance(false), row.chance(false));
            widen(row.chance(true), row.chance(true));
            return line(vendor_words::price(row));
        }
        case source_way::gift: {
            const user_data::gift_row& gift = vendors.get_gifts().at(detail);
            return {vendor_words::villager_name(gift.get_giver()), vendor_words::gift_conditions(book, gift), {}};
        }
        case source_way::trenya: {
            std::vector<int> costs;
            for (const int cost : vendors.trenya_costs()) {
                for (const user_data::trenya_row& row : vendors.brought_from(source.get_detail(), cost)) {
                    if (row.get_item_id() == item && row.get_amount() == source.get_amount()) {
                        costs.push_back(cost);
                        widen(row.get_chance(), row.get_chance());
                    }
                }
            }
            const QString most = vendor_words::points(costs.back());
            return line(QString::fromStdString(vendors.get_trenya_places().at(detail)), costs.size() > 1 ? QLocale().toString(costs.front()) + u"–"_s + most : most);
        }
        case source_way::farm: {
            const auto place = static_cast<user_data::farm_place>(source.get_detail());
            for (const user_data::farm_row& row : vendors.farm_gives(place, vendors.get_farm_stages().size())) {
                if (row.get_item_id() == item && row.get_amount() == source.get_amount()) {
                    widen(row.get_least(), row.get_most());
                }
            }
            return line(vendor_words::farm_name(place));
        }
        case source_way::veggie_trade: {
            std::vector<int> given;
            for (const user_data::veggie_trade& trade : vendors.get_veggie_trades().at(from.get_id())) {
                const int chance = (trade.get_first_id() == item ? 100 - user_data::vendor_book::SECOND_CHANCE : 0) + (trade.get_second_id() == item ? user_data::vendor_book::SECOND_CHANCE : 0);
                if (chance > 0) {
                    given.push_back(trade.get_given_id());
                    widen(chance, chance);
                }
            }
            source_line out = line({});
            if (const auto subject = get_data().get_catalog().of_item(given.front()); given.size() == 1 && subject) {
                out.notes.front().where = where_elder_is();
                out.notes.front().when = table_cell::link(qtTrId("vendor.for").arg(name_of(given.front())), *subject);
                return out;
            }
            QStringList names;
            for (const int one : given) {
                names << name_of(one);
            }
            out.notes.front().when = table_cell::quiet(qtTrId("vendor.for-items", static_cast<int>(given.size())).arg(given.size())).with_tip(names.join(u'\n'));
            out.notes.front().where = where_elder_is();
            return out;
        }
        case source_way::veggie_gift: return {name, {{table_cell::quiet({}), where_elder_is()}}, source_words::chance(source.get_chance().value())};
        default: break;
    }
    return {name, {{table_cell::quiet({}), table_cell::quiet({})}}, source.get_chance() ? source_words::chance(*source.get_chance()) : QString()};
}
