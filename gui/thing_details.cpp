#include "thing_details.h"

#include <algorithm>
#include <climits>
#include <map>
#include <tuple>
#include <utility>

#include <QCheckBox>
#include <QCoreApplication>
#include <QEvent>
#include <QGridLayout>
#include <QSignalBlocker>
#include <QHBoxLayout>
#include <QLabel>
#include <QVBoxLayout>

#include "card_colours.h"
#include "card_parts.h"
#include "icons.h"
#include "link_table.h"
#include "rank_words.h"
#include "ratio_label.h"
#include "reference_link.h"
#include "reference_thing.h"
#include "source_words.h"
#include "thing_look.h"
#include "tinted_label.h"
#include "way_words.h"
#include "zone_words.h"

using namespace Qt::Literals::StringLiterals;

namespace {
    constexpr int MARGIN = 16;
    constexpr int HEAD_ICON = 48;
    constexpr qreal HEAD_SIZE = 1.5; // of the font
    constexpr int KEY_ICON = 16;
    // a longer line is hard to read
    constexpr int DESCRIPTION_WIDTH = 560;
}

thing_details::thing_details(std::shared_ptr<const reference_data> data_arg, const user_data::reference_subject& subject, const QString& description, QWidget* parent)
    : QWidget(parent), data(std::move(data_arg)), body(new QVBoxLayout(this)) {
    body->setContentsMargins(MARGIN, MARGIN, MARGIN, MARGIN);
    body->setSpacing(ROW_GAP);
    const thing_look look = look_of(*data, subject);
    auto* head = new QHBoxLayout();
    head->setSpacing(12);
    const std::vector<user_data::quest_target> targets = subject.get_kind() == user_data::reference_kind::quest ? data->get_book().quest(subject.get_id()).get_targets() : std::vector<user_data::quest_target>{};
    if (targets.size() > 1) {
        // they leave no room for the name
        auto* above = new QHBoxLayout();
        above->setSpacing(12);
        add_targets(above, targets);
        above->addStretch(1);
        body->addLayout(above);
    }
    else if (!targets.empty()) {
        add_targets(head, targets);
    }
    else if (look.has_icon()) {
        head->addWidget(new ratio_label([look](const qreal ratio) { return look.draw(HEAD_ICON, ratio); }, HEAD_ICON, this));
    }
    QLabel* title = card_parts::text_label(look.get_name(), this);
    title->setObjectName("reference_title");
    QFont big = title->font();
    big.setPointSizeF(big.pointSizeF() * HEAD_SIZE);
    big.setBold(true);
    title->setFont(big);
    // the long names of quests
    title->setWordWrap(true);
    head->addWidget(title, 1);
    body->addLayout(head);
    lines << look.get_name();
    if (!description.isEmpty()) {
        auto* told = new tinted_label(description, muted_colour, this);
        told->setTextFormat(Qt::PlainText);
        told->setWordWrap(true);
        told->setMaximumWidth(DESCRIPTION_WIDTH);
        QFont italic = told->font();
        italic.setItalic(true);
        told->setFont(italic);
        body->addSpacing(ROW_GAP);
        body->addWidget(told);
        lines << description;
    }
}

void thing_details::add_targets(QBoxLayout* to, const std::vector<user_data::quest_target>& targets) {
    for (const user_data::quest_target& target : targets) {
        const thing_look look = look_of(*data, data->get_book().subject_of_creature(target.get_creature_id()));
        auto* picture = new ratio_label([look](const qreal ratio) { return look.draw(HEAD_ICON, ratio); }, HEAD_ICON, this);
        picture->setObjectName("quest_target");
        const QString count = target.get_count() > 1 ? source_words::amount(target.get_count()) : QString();
        picture->setToolTip(count.isEmpty() ? look.get_name() : look.get_name() + u" "_s + count);
        to->addWidget(picture);
        if (!count.isEmpty()) {
            to->addWidget(quiet(count));
        }
    }
}

void thing_details::add_text_line(const QString& line) {
    if (!text_ended) {
        lines << line;
    }
}

void thing_details::end_text() {
    text_ended = true;
}

void thing_details::add_heading(QBoxLayout* to, const QString& words) {
    if (to == body || to->count() > 0) {
        to->addSpacing(PART_GAP);
    }
    QLabel* heading = card_parts::text_label(words, this);
    QFont bold = heading->font();
    bold.setBold(true);
    heading->setFont(bold);
    to->addWidget(heading);
}

QGridLayout* thing_details::add_grid(QBoxLayout* to, const int wide_column) {
    auto* grid = new QGridLayout();
    grid->setHorizontalSpacing(GAP);
    grid->setVerticalSpacing(ROW_GAP);
    grid->setColumnStretch(wide_column, 1);
    to->addLayout(grid);
    return grid;
}

void thing_details::add_facts(QBoxLayout* to, const std::vector<std::pair<QString, QString>>& facts) {
    QGridLayout* grid = add_grid(to, 1);
    for (const auto& [name, value] : facts) {
        if (value.isEmpty()) {
            continue;
        }
        const int row = grid->rowCount();
        grid->addWidget(quiet(name), row, 0, Qt::AlignLeft | Qt::AlignTop);
        auto* told = card_parts::text_label(value, this);
        told->setWordWrap(true);
        grid->addWidget(told, row, 1);
        lines << name + u" "_s + value;
    }
}

link_table* thing_details::new_table(const int columns) {
    auto* table = new link_table(data, columns, this);
    connect(table, &link_table::link_clicked, this, &thing_details::link_clicked);
    return table;
}

void thing_details::order_tables(const table_kind kind) {
    for (link_table* const table : findChildren<link_table*>()) {
        if (table->get_kind() == kind) {
            table->set_order(orders[kind]);
        }
    }
}

void thing_details::set_orders(const table_orders& new_orders) {
    orders = new_orders;
    for (link_table* const table : findChildren<link_table*>()) {
        if (table->get_kind()) {
            table->set_order(orders[*table->get_kind()]);
        }
    }
    for (const auto& [kind, box] : group_switches) {
        const QSignalBlocker silence(box);
        box->setChecked(orders[kind].is_grouped());
    }
}

QCheckBox* thing_details::add_group_switch(QBoxLayout* to, const std::vector<table_kind>& kinds, const QString& text) {
    auto* box = new QCheckBox(text, this);
    box->setObjectName("group_rows");
    box->setChecked(orders[kinds.front()].is_grouped());
    connect(box, &QCheckBox::toggled, this, [this, kinds](const bool grouped) {
        for (const table_kind kind : kinds) {
            orders[kind].set_grouped(grouped);
            order_tables(kind);
        }
        settle_page();
        Q_EMIT orders_changed(orders);
    });
    group_switches.emplace_back(kinds.front(), box);
    to->addWidget(box);
    return box;
}

void thing_details::add_table_head(link_table* table, const table_kind kind, std::vector<table_cell> cells, const bool tells_more) {
    add_text_line(told_by(cells));
    table->add_head(kind, std::move(cells), tells_more);
    table->set_order(orders[kind]);
    connect(table, &link_table::order_chosen, this, [this, kind](const table_order& order) {
        orders.insert_or_assign(kind, order);
        order_tables(kind);
        Q_EMIT orders_changed(orders);
    });
}

void thing_details::settle_page() {
    // on its own the panel learns the new height a round of events later
    // the layouts in the layout of the page keep the old one until it is activated
    layout()->activate();
    if (parentWidget() != nullptr) {
        QEvent request(QEvent::LayoutRequest);
        QCoreApplication::sendEvent(parentWidget(), &request);
    }
}

void thing_details::moveEvent(QMoveEvent* event) {
    QWidget::moveEvent(event);
    for (link_table* const table : findChildren<link_table*>()) {
        table->pin_head();
    }
}

void thing_details::add_table_row(link_table* table, std::vector<table_cell> cells, const link_table_model::row_kind kind) {
    add_text_line(told_by(cells));
    table->add_row(std::move(cells), kind);
}

void thing_details::add_table_heading(link_table* table, const QString& heading, const QString& group) {
    add_text_line(heading);
    table->add_heading(heading, group);
}

void thing_details::add_table_title(link_table* table, const QString& title) {
    add_table_heading(table, title);
    table->set_line(link_table_model::row_line::below);
}

link_table* thing_details::chance_table(const QString& title, const bool with_names) {
    link_table* table = new_table(with_names ? 4 : 3);
    table->set_gap(link_table::SMALL_GAP);
    // the amount stays beside the name
    table->set_filling(with_names ? 2 : 1);
    table->set_giving({{with_names ? 1 : 0, link_table::LEAST_NAME}, {0, link_table::LEAST_NAME}});
    add_table_title(table, title);
    return table;
}

void thing_details::add_chances(link_table* table, const std::vector<chance_group>& groups, const bool with_names) {
    for (const chance_group& group : groups) {
        std::vector<chance_line> lines = group.lines;
        std::ranges::stable_sort(lines, std::ranges::greater(), [](const chance_line& one) { return std::pair(one.most, one.least); });
        for (std::size_t number = 0; number < lines.size(); number++) {
            const chance_line& line = lines[number];
            std::vector cells{line.thing, table_cell::quiet(line.amount > 1 ? source_words::amount(line.amount) : QString()), table_cell::number(line.chance, line.least, line.most)};
            if (with_names) {
                cells.insert(cells.begin(), table_cell::quiet(number == 0 ? group.name : QString()));
            }
            const bool is_between = with_names && number == 0 && &group != &groups.front();
            add_table_row(table, std::move(cells));
            if (is_between) {
                table->set_line(link_table_model::row_line::faint_above);
            }
        }
    }
}

void thing_details::add_gathering(link_table* table, const table_kind kind, const user_data::zone_page& zone, const std::vector<gather_column>& columns, const std::optional<int> area) {
    using user_data::gather_share;
    table->set_gap(link_table::SMALL_GAP);
    // the tip of the name tells the way that is gone
    table->set_giving({{0, link_table::LEAST_NAME + link_table::SIGN_GAP + link_table::SIGN_SIZE}, {1, 0}, {0, link_table::LEAST_NAME}});
    std::vector head{table_cell::left_head(qtTrId("table.item")), table_cell::left_head(qtTrId("table.method"))};
    for (const gather_column& one : columns) {
        head.push_back(table_cell::head(one.name));
    }
    add_table_head(table, kind, std::move(head));
    // the areas by the numbers on the picture, without them all in one
    std::map<std::tuple<int, int, user_data::gather_way, int>, std::vector<std::optional<gather_share>>> rows_of;
    for (std::size_t column = 0; column < columns.size(); column++) {
        for (const gather_share& share : columns[column].shares) {
            if (area && share.get_area() != *area) {
                continue;
            }
            const int place = share.get_area();
            std::vector<std::optional<gather_share>>& cells = rows_of[{zone.label_of(place).value_or(INT_MAX), place, share.get_way(), share.get_item_id()}];
            cells.resize(columns.size());
            cells[column] = cells[column] ? cells[column]->with(share.get_least()).with(share.get_most()) : share;
        }
    }
    std::optional<int> shown;
    for (const auto& [key, cells] : rows_of) {
        const auto& [label, place, way, item] = key;
        if (shown != place) {
            add_table_heading(table, zone_words::area_name(zone, place));
        }
        shown = place;
        std::vector row{item_cell(item), table_cell::quiet(zone_words::way_name(way))};
        for (const std::optional<gather_share>& share : cells) {
            row.push_back(share ? table_cell::number(zone_words::chance(*share), share->get_least(), share->get_most()) : table_cell::quiet({}));
        }
        add_table_row(table, std::move(row));
    }
}

table_cell thing_details::rank_cell(const user_data::quest_sign& sign) {
    return table_cell::quiet(rank_words::place(sign)).with_order(std::to_underlying(user_data::usual_rank(sign.get_rank())));
}

QString thing_details::told_by(const std::vector<table_cell>& cells) {
    QStringList told;
    for (const table_cell& cell : cells) {
        if (!cell.get_text().isEmpty()) {
            told << cell.get_text();
        }
    }
    return told.join(u" | "_s);
}

table_cell thing_details::item_cell(const int item_id) const {
    const auto subject = data->get_catalog().of_item(item_id);
    return subject ? table_cell::link(name_of(item_id), *subject) : table_cell::plain(name_of(item_id));
}

QString thing_details::name_of(const shown_thing& thing) const {
    return thing_look(data->get_game(), data->get_icons(), thing).get_name();
}

QWidget* thing_details::link(const shown_thing& thing) {
    const int* item = std::get_if<int>(&thing);
    const auto subject = item != nullptr ? data->get_catalog().of_item(*item) : data->get_catalog().of_gear(std::get<user_data::gear_ref>(thing));
    if (!subject) {
        return text(name_of(thing));
    }
    auto* out = new reference_link(*data, *subject, this);
    connect(out, &reference_link::clicked, this, &thing_details::link_clicked);
    return out;
}

QWidget* thing_details::text(const QString& words) {
    return card_parts::text_label(words, this);
}

QWidget* thing_details::quiet(const QString& words) {
    return new tinted_label(words, muted_colour, this);
}

QWidget* thing_details::key_sign() {
    auto* mark = new ratio_label(&key_mark, KEY_ICON, this);
    mark->setObjectName("key_mark");
    mark->setToolTip(qtTrId("cost.key-material"));
    mark->setFixedWidth(KEY_MARK_WIDTH);
    return mark;
}

void thing_details::add_draws(QBoxLayout* to, const std::vector<data_structures::weapon_draw>& draws, const bool of_stone) {
    if (draws.empty()) {
        return;
    }
    add_heading(to, way_words::draw_name());
    add_text_line(way_words::draw_name());
    link_table* table = new_table(2);
    std::vector<const data_structures::weapon_draw*> sorted;
    std::ranges::transform(draws, std::back_inserter(sorted), [](const data_structures::weapon_draw& one) { return &one; });
    std::ranges::stable_sort(sorted, std::ranges::greater(), &data_structures::weapon_draw::get_chance);
    for (const data_structures::weapon_draw* draw : sorted) {
        const user_data::gear_ref weapon(user_data::gear_kind::weapon, draw->get_weapon_id());
        const auto subject = of_stone ? data->get_catalog().of_gear(weapon) : std::nullopt;
        const table_cell other = !of_stone ? item_cell(draw->get_stone().get_item_id()) : subject ? table_cell::link(name_of(weapon), *subject) : table_cell::plain(name_of(weapon));
        const QString chance = source_words::chance(draw->get_chance());
        table->add_row({other, table_cell::number(chance, draw->get_chance())});
        add_text_line(other.get_text() + u" "_s + chance);
    }
    table->finish();
    to->addWidget(table);
}
