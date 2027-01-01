#include "creature_details.h"

#include <algorithm>
#include <array>
#include <iterator>
#include <map>
#include <ranges>
#include <set>
#include <tuple>

#include <QHBoxLayout>
#include <QLocale>
#include <QVBoxLayout>

#include "card_parts.h"
#include "creature_words.h"
#include "icons.h"
#include "link_table.h"
#include "rank_words.h"
#include "ratio_label.h"
#include "reference/weak_elements.h"
#include "route_drawing.h"
#include "search_session/weapon_words.h"
#include "source_words.h"
#include "zone_places.h"
#include "zone_words.h"

using namespace Qt::Literals::StringLiterals;

namespace {
    using user_data::ailment;
    using user_data::creature_gain;
    using user_data::gain_way;
    using user_data::weapon_attribute;

    constexpr int ICON = 16;
    constexpr int LEAST_AREAS = 45; // of a column, "Area 3" fits
    constexpr int LEAST_ROUTE = LEAST_AREAS + link_table::ICON_SIZE + link_table::ICON_GAP; // with its colour
    constexpr int LEAST_QUEST = 115;
    constexpr int LEAST_ZONE = 85;
    constexpr int FRAMES = 30; // of the game in a second
    // in the order of the weapon window
    constexpr std::array ELEMENTS{weapon_attribute::fire, weapon_attribute::water, weapon_attribute::thunder, weapon_attribute::ice, weapon_attribute::dragon};

    QString number(const int value) {
        return QLocale().toString(value);
    }

    QString element_name(const weapon_attribute element) {
        return QString::fromStdString(user_data::attribute_name(element));
    }

    QIcon ailment_icon(const ailment kind, const game_icons& icons) {
        switch (kind) {
            case ailment::poison: return attribute_icon(weapon_attribute::poison, icons);
            case ailment::paralysis: return attribute_icon(weapon_attribute::paralysis, icons);
            case ailment::sleep: return attribute_icon(weapon_attribute::sleep, icons);
            case ailment::stun: break;
        }
        return {};
    }
}

creature_details::creature_details(std::shared_ptr<const reference_data> data_arg, const int creature_id, const user_data::rank_filter filter, QWidget* parent, const zone_view& view)
    : mapped_details(data_arg, data_arg->get_book().subject_of_creature(creature_id), QString::fromStdString(data_arg->get_book().creature(creature_id).get_type()), parent, view), id(creature_id), creature(get_data().get_book().creature(creature_id)) {
    add_weakness();
    numbers.emplace(rows());
    add_parts();
    add_healths();
    add_statuses();
    add_gains(filter);
    add_zones(filter);
    add_quests(filter);
    rows()->addStretch(1);
}

void creature_details::add_weakness() {
    if (user_data::weakest_elements(creature.get_parts()).empty()) {
        return;
    }
    auto* row = new QHBoxLayout();
    row->setSpacing(4);
    row->addWidget(quiet(qtTrId("creature.weak-to")));
    QStringList told;
    for (const auto& [element, share] : user_data::elements_by_weakness(creature.get_parts())) {
        // closer together in a narrow panel
        row->addItem(new QSpacerItem(GAP, 0, QSizePolicy::Maximum));
        auto* icon = new ratio_label([element, icons = get_data().get_icons()](const qreal ratio) { return attribute_icon(element, *icons).pixmap({ICON, ICON}, ratio); }, ICON, this);
        icon->setToolTip(creature_words::element_name(element));
        row->addWidget(icon);
        row->addWidget(share > 0 ? text(number(share)) : quiet(number(share)));
        told << element_name(element) + u" "_s + number(share);
    }
    row->addStretch(1);
    rows()->addSpacing(PART_GAP);
    rows()->addLayout(row);
    add_text_line(qtTrId("creature.weak-to") + u" "_s + told.join(u", "_s));
}

void creature_details::add_parts() {
    link_table* table = new_table(4 + static_cast<int>(ELEMENTS.size()));
    table->set_gap(link_table::SMALL_GAP);
    add_table_heading(table, qtTrId("creature.parts"));
    std::vector head{table_cell::left_head(qtTrId("table.part")), table_cell::head(qtTrId("creature.cut")), table_cell::head(qtTrId("creature.impact")), table_cell::head(qtTrId("creature.shot"))};
    for (const weapon_attribute element : ELEMENTS) {
        head.push_back(table_cell::icon(attribute_icon(element, *get_data().get_icons()), creature_words::element_name(element)));
    }
    add_table_head(table, table_kind::parts, std::move(head));
    for (const user_data::creature_part& part : creature.get_parts()) {
        const user_data::target_part& share = part.get_share();
        std::vector cells{table_cell::plain(creature_words::part_name(id, creature, part.get_number())), table_cell::number(number(share.get_cut()), share.get_cut()),
                          table_cell::number(number(share.get_impact()), share.get_impact()), table_cell::number(number(share.get_shot()), share.get_shot())};
        for (const weapon_attribute element : ELEMENTS) {
            cells.push_back(table_cell::number(number(share.get_element(element)), share.get_element(element)));
        }
        add_table_row(table, std::move(cells));
    }
    table->finish();
    numbers->get_left()->addSpacing(PART_GAP);
    numbers->get_left()->addWidget(table);
    add_breaks();
    numbers->get_left()->addStretch(1);
}

void creature_details::add_breaks() {
    if (creature.get_breaks().empty()) {
        return;
    }
    // the stages of a part are in one row, two claws may break the same way
    std::vector<std::tuple<int, QString, std::set<int>>> told;
    std::map<QString, QIcon> marks; // of the needed element, by the note
    for (const user_data::creature_break& one : creature.get_breaks()) {
        const QString note = creature_words::break_note(one);
        if (const auto element = creature_words::needed_element(one)) {
            marks.emplace(note, attribute_icon(*element, *get_data().get_icons()));
        }
        const auto same = std::ranges::find_if(told, [&](const auto& row) { return std::get<0>(row) == one.get_part() && std::get<1>(row) == note; });
        (same != told.end() ? std::get<2>(*same) : std::get<2>(told.emplace_back(one.get_part(), note, std::set<int>()))).insert(one.get_times());
    }
    link_table* table = new_table(3);
    table->setObjectName("creature_breaks");
    add_table_heading(table, qtTrId("creature.breakable"));
    for (const auto& [part, note, times] : told) {
        QStringList counts;
        for (const int count : times) {
            counts << number(count);
        }
        add_table_row(table, {table_cell::plain(creature_words::part_name(id, creature, part)), table_cell::plain(qtTrId("creature.flinches", *times.rbegin()).arg(counts.join(u", "_s))), table_cell::quiet(note).with_mark(marks[note])});
    }
    table->finish();
    numbers->get_left()->addSpacing(PART_GAP);
    numbers->get_left()->addWidget(table);
}

void creature_details::add_healths() {
    link_table* table = new_table(2);
    add_table_heading(table, qtTrId("creature.health"));
    for (const user_data::health_range& one : creature.get_healths()) {
        const QString least = number(one.get_least());
        add_table_row(table, {table_cell::plain(rank_words::rank_name(one.get_rank())), table_cell::number(one.get_least() == one.get_most() ? least : least + u"–"_s + number(one.get_most()))});
    }
    table->finish();
    numbers->get_right()->addSpacing(PART_GAP);
    numbers->get_right()->addWidget(table);
}

void creature_details::add_statuses() {
    if (!creature.get_statuses().empty()) {
        link_table* table = new_table(4);
        add_table_heading(table, qtTrId("creature.status"));
        add_table_row(table, {table_cell::quiet({}), table_cell::head(qtTrId("creature.threshold")), table_cell::head(qtTrId("creature.growth")), table_cell::head(qtTrId("creature.drain"))});
        for (const user_data::creature_status& one : creature.get_statuses()) {
            const QString drain = one.get_drain() > 0 && one.get_drain_frames() > 0 ? qtTrId("creature.drain-in").arg(number(one.get_drain())).arg(QLocale().toString(one.get_drain_frames() / static_cast<double>(FRAMES))) : QString();
            add_table_row(table, {table_cell::plain(creature_words::ailment_name(one.get_kind())).with_mark(ailment_icon(one.get_kind(), *get_data().get_icons())), table_cell::number(number(one.get_threshold())),
                                  table_cell::number(u"+"_s + number(one.get_growth())), table_cell::number(drain)});
        }
        table->finish();
        numbers->get_right()->addSpacing(PART_GAP);
        numbers->get_right()->addWidget(table);
    }
    numbers->get_right()->addStretch(1);
}

void creature_details::add_gains(const user_data::rank_filter filter) {
    if (creature.get_gains().empty()) {
        return;
    }
    // the carves of a rank and its rewards
    std::map<user_data::guide_rank, std::array<std::vector<const creature_gain*>, 2>> of_ranks;
    for (const creature_gain& gain : creature.get_gains()) {
        if (user_data::shows(filter, gain.get_rank())) {
            of_ranks[gain.get_rank()].at(gain.get_way() < gain_way::capture ? 0 : 1).push_back(&gain);
        }
    }
    if (of_ranks.empty()) {
        add_heading(rows(), qtTrId("cost.materials"));
        add_text_line(qtTrId("cost.materials"));
        rows()->addWidget(quiet(qtTrId("reference.none-in-rank")));
        add_text_line(qtTrId("reference.none-in-rank"));
        return;
    }
    for (const auto& [rank, columns] : of_ranks) {
        const QString heading = qtTrId("creature.materials-in").arg(rank_words::rank_name(rank));
        add_heading(rows(), heading);
        add_text_line(heading);
        const column_pair& pair = gains.emplace_back(rows());
        add_gain(pair.get_left(), columns[0]);
        add_gain(pair.get_right(), columns[1]);
    }
}

void creature_details::add_gain(QVBoxLayout* to, const std::vector<const creature_gain*>& of_column) {
    if (of_column.empty()) {
        return;
    }
    link_table* table = new_table(3);
    add_table_head(table, table_kind::gains, {table_cell::left_head(qtTrId("table.item")), table_cell::head(qtTrId("table.amount")), table_cell::head(qtTrId("table.chance"))});
    for (const creature_gain* gain : of_column) {
        add_table_heading(table, creature_words::gain_name(id, creature, *gain));
        for (const user_data::chance_row& row : gain->get_rows()) {
            add_table_row(table, {item_cell(row.get_item_id()), table_cell::number(source_words::amount(row.get_amount()), row.get_amount()), table_cell::number(source_words::chance(row.get_chance()), row.get_chance())});
        }
    }
    table->finish();
    to->addWidget(table);
    to->addStretch(1);
}

void creature_details::add_zones(const user_data::rank_filter filter) {
    std::map<int, std::set<int>> areas;
    std::map<int, std::set<user_data::guide_rank>> ranks;
    std::set<int> on_map; // the zones that have it on their picture
    for (const auto& [zone, page] : get_data().get_book().get_zones()) {
        for (const user_data::zone_creature& one : page.get_creatures()) {
            if (one.get_creature_id() == id && user_data::shows(filter, one.get_rank())) {
                areas[zone].insert(one.get_area());
                ranks[zone].insert(user_data::usual_rank(one.get_rank()));
                if (creature.is_large() || zone_places::is_on_picture(page, one)) {
                    on_map.insert(zone);
                }
            }
        }
    }
    if (areas.empty()) {
        return;
    }
    add_heading(rows(), qtTrId("creature.found-in"));
    add_text_line(qtTrId("creature.found-in"));
    link_table* table = new_table(creature.is_large() ? 4 : 3);
    table->setObjectName("creature_zones");
    if (creature.is_large()) {
        table->set_giving({{2, LEAST_ROUTE}, {1, 0}, {3, LEAST_AREAS}, {0, link_table::LEAST_NAME}, {2, LEAST_AREAS}});
        add_table_row(table, {table_cell::quiet({}), table_cell::quiet(qtTrId("quest.rank")), table_cell::quiet(qtTrId("creature.starts-in")), table_cell::quiet(qtTrId("creature.sleeps-in"))});
    }
    else {
        table->set_giving({{2, link_table::LEAST_NAME}, {1, 0}, {0, link_table::LEAST_NAME}});
    }
    const user_data::reference_book& book = get_data().get_book();
    for (const auto& [zone, in_zone] : areas) {
        const user_data::zone_page& page = book.zone(zone);
        const table_cell name = table_cell::link(QString::fromStdString(page.get_name()), {user_data::reference_kind::zone, zone});
        const auto row_of = [&page](const table_cell& first, const std::set<user_data::guide_rank>& in_ranks, const std::set<int>& starts) {
            QStringList told;
            std::ranges::transform(in_ranks, std::back_inserter(told), rank_words::short_name);
            return std::vector{first, table_cell::quiet(told.join(u", "_s)), table_cell::quiet(zone_words::areas(page, starts))};
        };
        const std::vector<user_data::zone_route> routes = book.routes_of(id, zone, filter);
        // a small one and a zone with one area have none
        if (routes.empty()) {
            std::vector row = row_of(name, ranks.at(zone), in_zone);
            row.resize(creature.is_large() ? 4 : 3, table_cell::quiet({}));
            add_table_row(table, std::move(row));
        }
        for (std::size_t number = 0; number < routes.size(); number++) {
            const user_data::zone_route& one = routes[number];
            std::vector row = row_of(number == 0 ? name : table_cell::quiet({}), one.get_ranks(), one.get_areas());
            row.back() = route_cell(page, one, number, one.get_areas());
            row.push_back(table_cell::quiet(zone_words::sleeps(page, one.get_sleep())));
            add_table_row(table, std::move(row));
        }
    }
    table->finish();
    rows()->addWidget(table);
    add_zone_choice(on_map | std::ranges::to<std::vector>(), book.subject_of_creature(id), filter);
}

table_cell creature_details::route_cell(const user_data::zone_page& zone, const user_data::zone_route& route, const std::size_t number, const std::set<int>& starts) const {
    const table_cell out = table_cell::quiet(zone_words::areas(zone, starts));
    return route.get_route() != nullptr ? out.with_mark(route_drawing::sign(number, devicePixelRatioF())) : out;
}

void creature_details::add_quests(const user_data::rank_filter filter) {
    const user_data::reference_book& book = get_data().get_book();
    std::vector<const user_data::quest_page*> shown;
    for (const int quest : creature.get_quests()) {
        if (const user_data::quest_page& page = book.quest(quest); user_data::shows(filter, page.get_sign().get_rank())) {
            shown.push_back(&page);
        }
    }
    const QString heading = shown.empty() ? qtTrId("reference.quests") : qtTrId("reference.hits").arg(qtTrId("reference.quests")).arg(shown.size());
    add_heading(rows(), heading);
    add_text_line(heading);
    if (shown.empty()) {
        rows()->addWidget(quiet(qtTrId("reference.none-in-rank")));
        add_text_line(qtTrId("reference.none-in-rank"));
        return;
    }
    const bool large = creature.is_large();
    link_table* table = new_table(large ? 6 : 5);
    table->setObjectName("creature_quests");
    const table_cell quest_head = table_cell::left_head(qtTrId("table.quest"));
    const table_cell rank_head = table_cell::left_head(qtTrId("quest.rank"));
    const table_cell zone_head = table_cell::left_head(qtTrId("zone.zone"));
    const table_cell health_head = table_cell::head(qtTrId("creature.health"));
    if (large) {
        table->set_giving({{1, 0}, {0, LEAST_QUEST}, {2, LEAST_ZONE}, {0, link_table::LEAST_NAME}, {3, LEAST_ROUTE}, {2, LEAST_AREAS}, {3, 0}});
        add_table_head(table, table_kind::monster_quests, {quest_head, rank_head, zone_head, table_cell::quiet(qtTrId("creature.starts-in")), table_cell::quiet({}), health_head});
    }
    else {
        table->set_giving({{1, 0}, {0, LEAST_QUEST}, {2, link_table::LEAST_NAME}, {0, link_table::LEAST_NAME}});
        add_table_head(table, table_kind::monster_quests, {quest_head, rank_head, zone_head, table_cell::quiet({}), health_head});
    }
    std::map<int, std::vector<user_data::zone_route>> of_zones;
    for (const user_data::quest_page* page : shown) {
        const user_data::zone_page& zone = book.zone(page->get_zone_id());
        if (large && !of_zones.contains(page->get_zone_id())) {
            of_zones.emplace(page->get_zone_id(), book.routes_of(id, page->get_zone_id(), filter));
        }
        for (const user_data::quest_creature& one : page->get_creatures()) {
            if (one.get_creature_id() != id) {
                continue;
            }
            const QString count = large && one.get_count() > 1 ? source_words::amount(one.get_count()) : QString();
            std::vector row{table_cell::link(QString::fromStdString(page->get_texts().get_name()), {user_data::reference_kind::quest, page->get_id()}), rank_cell(page->get_sign()),
                            table_cell::link(QString::fromStdString(zone.get_name()), {user_data::reference_kind::zone, page->get_zone_id()}), table_cell::number(count), table_cell::number(qtTrId("creature.health-of").arg(number(one.get_health())), one.get_health())};
            if (!large) {
                add_table_row(table, std::move(row));
                continue;
            }
            std::vector<table_cell> ways;
            for (const user_data::quest_route& way : one.get_routes()) {
                const std::vector<user_data::zone_route>& all = of_zones.at(page->get_zone_id());
                const auto found = std::ranges::find_if(all, [&way](const user_data::zone_route& other) { return other.get_ids().contains(way.get_id()); });
                ways.push_back(route_cell(zone, *found, static_cast<std::size_t>(found - all.begin()), way.get_areas()));
            }
            if (ways.empty()) {
                ways.push_back(table_cell::quiet(zone_words::areas(zone, one.get_areas())));
            }
            row.insert(row.begin() + 3, ways.front());
            add_table_row(table, std::move(row));
            // two of them go different ways
            for (const table_cell& way : ways | std::views::drop(1)) {
                std::vector next(6, table_cell::quiet({}));
                next[3] = way;
                add_table_row(table, std::move(next), link_table_model::row_kind::more);
            }
        }
    }
    table->finish();
    rows()->addWidget(table);
}

void creature_details::fit(const int width) {
    mapped_details::fit(width);
    column_pair::fit({&*numbers, 1}, room());
    column_pair::fit(gains, room());
}
