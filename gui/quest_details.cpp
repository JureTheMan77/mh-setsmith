#include "quest_details.h"

#include <algorithm>

#include <QBoxLayout>
#include <QLocale>

#include "cost_text.h"
#include "link_table.h"
#include "rank_words.h"
#include "reference_thing.h"
#include "source_words.h"
#include "zone_map.h"
#include "zone_words.h"

using namespace Qt::Literals::StringLiterals;

namespace {
    // the lines are as wide as the screen of the game
    QString in_one_line(const std::string& text) {
        return QString::fromStdString(text).replace(u'\n', u' ');
    }

    constexpr int MAP_ROOM = 480; // a nearer map is pulled around in it

    QString money(const int value) {
        return money_text(static_cast<std::uint64_t>(value));
    }
}

quest_details::quest_details(std::shared_ptr<const reference_data> data_arg, const int quest, const std::set<int>& cleared, QWidget* parent)
    : thing_details(data_arg, {user_data::reference_kind::quest, quest}, {}, parent) {
    const user_data::quest_page& page = get_data().get_book().quest(quest);
    const bool noted = !cleared.empty() && page.get_clear_bit();
    const bool done = noted && cleared.contains(*page.get_clear_bit());
    rows()->addSpacing(PART_GAP);
    add_facts(rows(), {
        {qtTrId("quest.cleared"), !noted ? QString() : done ? qtTrId("quest.yes") : qtTrId("quest.no")},
        {qtTrId("quest.given-by"), rank_words::place(page.get_sign())},
        // where the first quests of the guild stand is above, those of the village are of the same rank
        {qtTrId("quest.rank"), page.get_sign().get_rank() == user_data::guide_rank::first ? qtTrId("rank.low") : rank_words::rank_name(page.get_sign().get_rank())},
        {qtTrId("quest.goal"), in_one_line(page.get_texts().get_goal())},
        {qtTrId("quest.penalty"), money(page.get_terms().get_penalty())},
    });
    add_card(quest, done);
    add_creatures(page);
    add_routes(page);
    columns.emplace(rows());
    add_rewards(page);
    add_supplies(page);
    add_changes(page);
    rows()->addStretch(1);
}

void quest_details::add_card(const int quest, const bool cleared) {
    rows()->addSpacing(PART_GAP);
    card = new quest_card(get_data().get_book(), quest, cleared, this);
    rows()->addWidget(card);
    for (const QString& line : card->text_lines()) {
        add_text_line(line);
    }
    auto* turns = new QHBoxLayout();
    const auto turn = [&](const char* name, const char* icon, const Qt::ArrowType arrow, const QString& tip, const int by) {
        auto* button = new QToolButton(this);
        button->setObjectName(name);
        button->setIcon(QIcon::fromTheme(icon));
        if (button->icon().isNull()) {
            button->setArrowType(arrow);
        }
        button->setToolTip(tip);
        connect(button, &QToolButton::clicked, card, [this, by] { card->turn(by); });
        turns->addWidget(button);
        return button;
    };
    back = turn("card_back", "go-previous", Qt::LeftArrow, qtTrId("card.previous"), -1);
    forward = turn("card_next", "go-next", Qt::RightArrow, qtTrId("card.next"), 1);
    turns->addStretch(1);
    rows()->addLayout(turns);
    connect(card, &quest_card::turned, this, &quest_details::show_turns);
}

void quest_details::show_turns() {
    for (QToolButton* const button : {back, forward}) {
        button->setVisible(card->get_shown() < quest_card::PAGES);
    }
    back->setEnabled(card->can_turn(-1));
    forward->setEnabled(card->can_turn(1));
}

void quest_details::add_creatures(const user_data::quest_page& quest) {
    const user_data::reference_book& book = get_data().get_book();
    const user_data::zone_page& zone = book.zone(quest.get_zone_id());
    link_table* table = new_table(4);
    table->set_giving({{1, link_table::LEAST_NAME}, {0, link_table::LEAST_NAME}});
    add_table_heading(table, qtTrId("zone.zone"));
    add_table_row(table, {table_cell::link(QString::fromStdString(zone.get_name()), {user_data::reference_kind::zone, quest.get_zone_id()}), table_cell::quiet({}), table_cell::quiet({}), table_cell::quiet({})});
    if (!quest.get_creatures().empty()) {
        add_table_heading(table, qtTrId("creature.monsters"));
    }
    for (const user_data::quest_creature& one : quest.get_creatures()) {
        const user_data::creature_page& creature = book.creature(one.get_creature_id());
        // the small ones come back, their number tells nothing
        const QString count = creature.is_large() && one.get_count() > 1 ? source_words::amount(one.get_count()) : QString();
        add_table_row(table, {table_cell::link(QString::fromStdString(creature.get_name()), book.subject_of_creature(one.get_creature_id())), table_cell::quiet(zone_words::areas(zone, one.get_areas())), table_cell::number(count),
                              table_cell::number(qtTrId("creature.health-of").arg(QLocale().toString(one.get_health())))});
    }
    table->finish();
    rows()->addSpacing(PART_GAP);
    rows()->addWidget(table);
}

void quest_details::add_routes(const user_data::quest_page& quest) {
    const user_data::reference_book& book = get_data().get_book();
    const user_data::zone_page& zone = book.zone(quest.get_zone_id());
    std::vector<shown_route> routes;
    std::vector<map_mark> starts;
    for (const user_data::quest_creature& one : quest.get_creatures()) {
        for (const int route : one.get_routes()) {
            routes.push_back({one.get_creature_id(), &book.route(route)});
        }
        for (const user_data::zone_creature& start : zone.get_creatures()) {
            if (!one.get_routes().empty() && start.get_creature_id() == one.get_creature_id() && start.get_rank() == quest.get_sign().get_rank() && one.get_areas().contains(start.get_area())) {
                const thing_look look = look_of(get_data(), book.subject_of_creature(one.get_creature_id()));
                starts.push_back({map_layer::large_monsters, one.get_creature_id(), start.get_area(), {start.get_spot().get_x(), start.get_spot().get_y()}, look,
                                  shown_sheet({sheet_line(std::nullopt, look.get_name())}, {sheet_part({}, {sheet_line(std::nullopt, qtTrId("zone.starts-in").arg(zone_words::area_name(zone, start.get_area())))})})});
            }
        }
    }
    if (routes.empty()) {
        return;
    }
    link_table* table = routes_table(zone, routes);
    table->setObjectName("quest_routes");
    map = new zone_map(zone.get_picture(), std::move(starts), {.layers = {map_layer::large_monsters}, .zoom = 0}, this);
    map->setObjectName("quest_map");
    connect(map, &zone_map::creature_clicked, this, [this](const int creature) { Q_EMIT link_clicked(get_data().get_book().subject_of_creature(creature)); });
    rows()->addSpacing(PART_GAP);
    add_map_controls(rows(), map);
    add_drawn_routes(rows(), map, routes);
    rows()->addWidget(map);
    rows()->addSpacing(ROW_GAP);
    rows()->addWidget(table);
}

void quest_details::add_changes(const user_data::quest_page& quest) {
    if (quest.get_changes().empty()) {
        return;
    }
    const user_data::zone_page& zone = get_data().get_book().zone(quest.get_zone_id());
    add_heading(rows(), qtTrId("zone.different-here"));
    add_text_line(qtTrId("zone.different-here"));
    link_table* table = new_table(3);
    add_gathering(table, zone, {{{}, zone.shares_of(quest.get_changes())}});
    table->finish();
    rows()->addWidget(table);
}

void quest_details::add_rewards(const user_data::quest_page& quest) {
    link_table* table = new_table(3);
    for (const user_data::quest_reward& reward : quest.get_rewards()) {
        add_table_heading(table, source_words::reward_name(reward));
        for (const user_data::chance_row& row : reward.get_rows()) {
            add_table_row(table, {item_cell(row.get_item_id()), table_cell::number(source_words::amount(row.get_amount())), table_cell::number(source_words::chance(reward, row))});
        }
    }
    table->finish();
    columns->get_left()->addSpacing(PART_GAP);
    columns->get_left()->addWidget(table);
    columns->get_left()->addStretch(1);
}

void quest_details::add_supplies(const user_data::quest_page& quest) {
    if (quest.get_supplies().empty()) {
        return;
    }
    link_table* table = new_table(2);
    add_table_heading(table, qtTrId("quest.supply-box"));
    for (const user_data::supply_row& row : quest.get_supplies()) {
        add_table_row(table, {item_cell(row.get_item_id()), table_cell::number(source_words::amount(row.get_amount()))});
    }
    table->finish();
    columns->get_right()->addSpacing(PART_GAP);
    columns->get_right()->addWidget(table);
    columns->get_right()->addStretch(1);
}

void quest_details::fit(const int width) {
    const QMargins edges = rows()->contentsMargins();
    const int room = width - edges.left() - edges.right();
    card->fit(room);
    show_turns();
    if (map != nullptr) {
        map->fit(std::min(room, MAP_ROOM));
    }
    column_pair::fit({&*columns, 1}, room);
}
