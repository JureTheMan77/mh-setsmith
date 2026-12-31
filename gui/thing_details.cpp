#include "thing_details.h"

#include <algorithm>
#include <climits>
#include <map>
#include <tuple>
#include <utility>

#include <QCheckBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QToolButton>
#include <QVBoxLayout>

#include "card_colours.h"
#include "card_parts.h"
#include "flow_layout.h"
#include "icons.h"
#include "link_table.h"
#include "ratio_label.h"
#include "reference_link.h"
#include "reference_thing.h"
#include "route_drawing.h"
#include "source_words.h"
#include "thing_look.h"
#include "tinted_label.h"
#include "way_words.h"
#include "zone_map.h"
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

void thing_details::add_table_row(link_table* table, std::vector<table_cell> cells) {
    QStringList told;
    for (const table_cell& cell : cells) {
        if (!cell.get_text().isEmpty()) {
            told << cell.get_text();
        }
    }
    add_text_line(told.join(u" | "_s));
    table->add_row(std::move(cells));
}

void thing_details::add_table_heading(link_table* table, const QString& heading) {
    add_text_line(heading);
    table->add_heading(heading);
}

void thing_details::add_gathering(link_table* table, const user_data::zone_page& zone, const std::vector<gather_column>& columns, const std::optional<int> area) {
    using user_data::gather_share;
    table->set_gap(link_table::SMALL_GAP);
    // the tip of the name tells the way that is gone
    table->set_giving({{0, link_table::LEAST_NAME + link_table::SIGN_GAP + link_table::SIGN_SIZE}, {1, 0}, {0, link_table::LEAST_NAME}});
    if (std::ranges::any_of(columns, [](const gather_column& one) { return !one.name.isEmpty(); })) {
        std::vector head{table_cell::quiet({}), table_cell::quiet({})};
        for (const gather_column& one : columns) {
            head.push_back(table_cell::head(one.name));
        }
        add_table_row(table, std::move(head));
    }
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
            row.push_back(table_cell::number(share ? zone_words::chance(*share) : QString()));
        }
        add_table_row(table, std::move(row));
    }
}

link_table* thing_details::routes_table(const user_data::zone_page& zone, const std::vector<shown_route>& routes) {
    link_table* table = new_table(3);
    table->set_giving({{1, link_table::LEAST_NAME}, {0, link_table::LEAST_NAME}});
    add_table_heading(table, qtTrId("creature.routes"));
    add_table_row(table, {table_cell::quiet({}), table_cell::quiet(qtTrId("creature.route")), table_cell::quiet(qtTrId("creature.sleeps-in"))});
    const QIcon asleep = attribute_icon(user_data::weapon_attribute::sleep, *data->get_icons());
    for (std::size_t number = 0; number < routes.size(); number++) {
        const auto& [creature, route] = routes[number];
        const table_cell name = table_cell::link(QString::fromStdString(data->get_book().creature(creature).get_name()), data->get_book().subject_of_creature(creature));
        if (route == nullptr) {
            add_table_row(table, {name, table_cell::quiet(qtTrId("creature.not-simulated")), table_cell::quiet({})});
            continue;
        }
        const auto& nest = route->get_nest();
        const table_cell sleeps = table_cell::plain(nest ? zone_words::area_name(zone, nest->get_area()) : QString());
        add_table_row(table, {name, table_cell::plain(zone_words::route(zone, *route)).with_mark(route_drawing::sign(number, devicePixelRatioF())), nest ? sleeps.with_mark(asleep) : sleeps});
    }
    table->finish();
    return table;
}

void thing_details::add_drawn_routes(QBoxLayout* to, zone_map* map, const std::vector<shown_route>& routes) {
    if (std::ranges::all_of(routes, [](const shown_route& one) { return one.route == nullptr; })) {
        return;
    }
    auto* switches = new flow_layout(PART_GAP);
    std::vector<map_route> drawn;
    for (std::size_t number = 0; number < routes.size(); number++) {
        const auto& [creature, route] = routes[number];
        if (route == nullptr) {
            continue;
        }
        const std::size_t place = drawn.size();
        // the others keep their colours when it is simulated
        drawn.push_back(route_drawing::on_map(*route, number));
        auto* box = new QCheckBox(QString::fromStdString(data->get_book().creature(creature).get_name()), this);
        box->setObjectName("route_switch");
        box->setIcon(route_drawing::sign(number, devicePixelRatioF()));
        box->setChecked(true);
        connect(box, &QCheckBox::toggled, map, [map, place](const bool shown) { map->show_route(place, shown); });
        switches->addWidget(box);
    }
    map->show_routes(std::move(drawn), attribute_icon(user_data::weapon_attribute::sleep, *data->get_icons()));
    to->addLayout(switches);
    to->addSpacing(GAP);
}

void thing_details::add_map_controls(QBoxLayout* to, zone_map* map) {
    auto* row = new QHBoxLayout();
    row->setSpacing(GAP);
    const auto step = [&](const char* name, const char* icon, const QString& sign, const QString& tip, const bool nearer) {
        auto* button = new QToolButton(this);
        button->setObjectName(name);
        button->setIcon(QIcon::fromTheme(icon));
        if (button->icon().isNull()) {
            button->setText(sign);
        }
        button->setToolTip(tip);
        const auto enable = [map, button, nearer] { button->setEnabled(map->can_step(nearer)); };
        enable();
        connect(button, &QToolButton::clicked, map, [map, nearer] { map->step_zoom(nearer, QRectF(map->rect()).center()); });
        connect(map, &zone_map::zoom_changed, button, enable);
        row->addWidget(button);
    };
    step("zoom_out", "zoom-out", u"−"_s, qtTrId("zone.zoom-out"), false);
    step("zoom_in", "zoom-in", u"+"_s, qtTrId("zone.zoom-in"), true);
    QWidget* told = quiet(qtTrId("zone.zoom-wheel"));
    told->setObjectName("zoom_told");
    row->addWidget(told);
    row->addStretch(1);
    to->addLayout(row);
    to->addSpacing(GAP);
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
    QGridLayout* grid = add_grid(to, 2);
    for (const data_structures::weapon_draw& draw : draws) {
        const shown_thing other = of_stone ? shown_thing(user_data::gear_ref(user_data::gear_kind::weapon, draw.get_weapon_id())) : shown_thing(draw.get_stone().get_item_id());
        const QString chance = u"%1%"_s.arg(draw.get_chance());
        const int row = grid->rowCount();
        grid->addWidget(link(other), row, 0, Qt::AlignLeft);
        grid->addWidget(text(chance), row, 1, Qt::AlignRight);
        add_text_line(name_of(other) + u" "_s + chance);
    }
}
