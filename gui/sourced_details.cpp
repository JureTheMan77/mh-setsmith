#include "sourced_details.h"

#include <algorithm>
#include <iterator>
#include <optional>
#include <ranges>
#include <set>
#include <utility>

#include <QCheckBox>
#include <QHBoxLayout>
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

    constexpr int MOST_CHANCE = 100; // in one list the prices stay apart from the chances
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
    auto* head = new QHBoxLayout();
    head->setSpacing(PART_GAP);
    add_heading(head, heading);
    add_text_line(heading);
    rows()->addSpacing(PART_GAP);
    rows()->addLayout(head);
    if (shown.empty()) {
        const QString none = !all.empty() ? qtTrId("reference.none-in-rank") : get_data().get_book().is_only_lent(item) ? qtTrId("source.only-lent") : qtTrId("source.none");
        rows()->addWidget(quiet(none));
        add_text_line(none);
        return;
    }
    std::vector<source_line> told_lines;
    std::ranges::transform(shown, std::back_inserter(told_lines), [this, item](const user_data::material_source* one) { return line_of(item, *one); });
    const auto has_chance = [&](const bool of_vendors) {
        return std::ranges::any_of(std::views::zip(shown, told_lines), [of_vendors](const auto& each) {
            const auto& [source, line] = each;
            return (source->get_way() >= user_data::source_way::shop) == of_vendors && !line.is_price && !line.chance.get_text().isEmpty();
        });
    };
    link_table* table = nullptr;
    bool can_be_flat = false;
    const auto finish = [&] {
        if (table != nullptr) {
            table->finish();
            can_be_flat = can_be_flat || table->get_rows().can_be_flat();
            rows()->addWidget(table);
        }
    };
    std::optional<user_data::source_way> way;
    for (const auto& [one, told] : std::views::zip(shown, told_lines)) {
        // the vendors have longer notes, they have columns of their own
        if (const bool of_vendors = one->get_way() >= user_data::source_way::shop; table == nullptr || (of_vendors && *way < user_data::source_way::shop)) {
            finish();
            if (table != nullptr) {
                rows()->addSpacing(ROW_GAP);
            }
            table = new_table(5);
            table->set_group_name(qtTrId("table.type"));
            const table_cell from = table_cell::left_head(qtTrId("table.from"));
            const table_cell amount = table_cell::head(qtTrId("table.amount"));
            if (of_vendors) {
                table->set_condition(1);
                const bool priced = std::ranges::any_of(told_lines, [](const source_line& each) { return each.is_price; });
                const QString last = has_chance(true) ? priced ? qtTrId("table.price-or-chance") : qtTrId("table.chance") : priced ? qtTrId("vendor.price") : QString();
                add_sort_head(table, table_kind::vendor_sources, {from, table_cell::quiet({}), table_cell::quiet({}), amount, table_cell::head(last)});
            }
            else {
                // the areas and the like, the name, the rank
                table->set_giving({{2, 0}, {0, link_table::LEAST_NAME}, {1, link_table::LEAST_NAME}});
                add_sort_head(table, table_kind::sources, {from, table_cell::left_head(qtTrId("quest.rank")), table_cell::quiet({}), amount, table_cell::head(has_chance(false) ? qtTrId("table.chance") : QString())});
            }
        }
        if (way != one->get_way()) {
            way = one->get_way();
            const auto count = std::ranges::count(shown, *way, &user_data::material_source::get_way);
            add_table_heading(table, qtTrId("reference.hits").arg(source_words::way_name(*way)).arg(count), source_words::way_name(*way));
        }
        const table_cell& when = told.notes.front().when;
        const bool ranked = one->get_way() < user_data::source_way::shop && one->get_rank();
        add_table_row(table, {table_cell::link(told.name, one->get_from()), ranked ? when.with_order(std::to_underlying(user_data::usual_rank(*one->get_rank()))) : when, told.notes.front().where,
                              one->get_amount() > 0 ? table_cell::number(source_words::amount(one->get_amount()), one->get_amount()) : table_cell::quiet({}), told.chance});
        for (const condition_line& more : told.notes | std::views::drop(1)) {
            add_table_row(table, {table_cell::quiet({}), more.when, more.where, table_cell::quiet({}), table_cell::quiet({})}, link_table_model::row_kind::more);
        }
    }
    finish();
    if (can_be_flat) {
        add_group_switch(head, {table_kind::sources, table_kind::vendor_sources}, qtTrId("source.group-by-type"));
    }
    head->addStretch(1);
}

sourced_details::source_line sourced_details::line_of(const int item, const user_data::material_source& source) const {
    const user_data::reference_book& book = get_data().get_book();
    const int id = source.get_from().get_id();
    if (source.get_way() >= user_data::source_way::shop) {
        return vendor_line_of(item, source);
    }
    const auto line = [](const QString& name, const QString& place, const QString& note, const table_cell& chance) { return source_line{name, {{table_cell::quiet(place), table_cell::quiet(note)}}, chance}; };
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
        return line(QString::fromStdString(zone.get_name()), rank_words::rank_name(*source.get_rank()), zone_words::areas(zone, areas), all ? table_cell::number(zone_words::chance(*all), all->get_least(), all->get_most()) : table_cell::quiet({}));
    }
    const table_cell chance = source.get_chance() ? table_cell::number(source_words::chance(*source.get_chance()), *source.get_chance()) : table_cell::quiet({});
    const auto detail = static_cast<std::size_t>(source.get_detail());
    if (source.get_from().get_kind() == user_data::reference_kind::quest) {
        const user_data::quest_page& quest = book.quest(id);
        const QString name = QString::fromStdString(quest.get_texts().get_name());
        if (source.get_way() != user_data::source_way::reward) {
            return line(name, rank_words::place(quest.get_sign()), {}, chance);
        }
        const user_data::quest_reward& reward = quest.get_rewards().at(detail);
        const user_data::chance_row row(item, source.get_amount(), source.get_chance().value());
        return line(name, rank_words::place(quest.get_sign()), source_words::reward_note(reward), table_cell::number(source_words::chance(reward, row), source_words::share(reward, row)));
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
    const auto line = [&](const QString& place, const QString& note = {}) { return source_line{name, {{table_cell::quiet(place), table_cell::quiet(note)}}, range ? table_cell::number(vendor_words::chance(range->first, range->second), range->first, range->second) : table_cell::quiet({})}; };
    const auto where_elder_is = [&] { return table_cell::quiet(zone_words::area_name(book.zone(from.get_id()), vendors.get_veggie_spots().at(from.get_id()).front().get_area())); };
    switch (source.get_way()) {
        case source_way::shop:
        case source_way::points: {
            const user_data::shop_row& row = vendors.sold_by(static_cast<user_data::vendor>(from.get_id())).at(detail);
            const QString price = source.get_way() == source_way::points ? vendor_words::points(row.get_price()) : money_text(static_cast<std::uint64_t>(row.get_price()));
            return {name, vendor_words::conditions(book, row.get_after()), table_cell::number(price, MOST_CHANCE + row.get_price()), true};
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
            return {vendor_words::villager_name(gift.get_giver()), vendor_words::gift_conditions(book, gift), table_cell::quiet({})};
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
        case source_way::veggie_gift: return {name, {{table_cell::quiet({}), where_elder_is()}}, table_cell::number(source_words::chance(source.get_chance().value()), *source.get_chance())};
        default: break;
    }
    return {name, {{table_cell::quiet({}), table_cell::quiet({})}}, source.get_chance() ? table_cell::number(source_words::chance(*source.get_chance()), *source.get_chance()) : table_cell::quiet({})};
}
