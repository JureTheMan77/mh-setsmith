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

    QString money(const int value) {
        return money_text(static_cast<std::uint64_t>(value));
    }
}

quest_details::quest_details(std::shared_ptr<const reference_data> data_arg, const int quest, const std::set<int>& cleared, QWidget* parent, const zone_view& view)
    : mapped_details(data_arg, {user_data::reference_kind::quest, quest}, {}, parent, view) {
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
    add_map(page);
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

void quest_details::add_map(const user_data::quest_page& quest) {
    const user_data::reference_book& book = get_data().get_book();
    const user_data::zone_page& zone = book.zone(quest.get_zone_id());
    const zone_places places(share_data(), quest.get_zone_id(), {quest.get_sign().get_rank()}, {});
    std::vector<shown_route> routes;
    bool large = false;
    for (const user_data::quest_creature& one : quest.get_creatures()) {
        large = large || book.creature(one.get_creature_id()).is_large();
        for (const user_data::quest_route& route : one.get_routes()) {
            routes.push_back({one.get_creature_id(), {book.route(route.get_id()), book.sleep_of(route.get_id()), {route.get_id()}, route.get_areas(), {quest.get_sign().get_rank()}}});
        }
    }
    std::vector<map_mark> marks = places.marks();
    std::erase_if(marks, [&](const map_mark& mark) {
        switch (mark.layer) {
            // this one has other points than the rest of its rank
            case map_layer::gathering: return !quest.get_changes().empty();
            case map_layer::veggie_elder: return false;
            default: return std::ranges::none_of(quest.get_creatures(), [&](const user_data::quest_creature& one) { return one.get_creature_id() == mark.id && one.get_areas().contains(mark.area); });
        }
    });
    const std::set<map_layer> layers = large ? std::set{map_layer::large_monsters} : std::set{map_layer::gathering, map_layer::small_monsters, map_layer::veggie_elder};
    auto* drawn = new zone_map(zone.get_picture(), std::move(marks), {.layers = layers, .zoom = get_view().zoom, .frames = get_view().frames}, this);
    drawn->setObjectName("quest_map");
    drawn->frame_secret(places.secret_place());
    take_map(drawn);
    connect(drawn, &zone_map::point_clicked, this, [this, id = quest.get_zone_id()] { Q_EMIT link_clicked({user_data::reference_kind::zone, id}); });
    rows()->addSpacing(PART_GAP);
    add_layer_switches(rows(), drawn, layers);
    add_drawn_routes(rows(), drawn, zone, routes);
    rows()->addWidget(drawn);
    if (!routes.empty()) {
        rows()->addSpacing(ROW_GAP);
        rows()->addWidget(route_cards(zone, routes));
    }
}

void quest_details::add_changes(const user_data::quest_page& quest) {
    if (quest.get_changes().empty()) {
        return;
    }
    const user_data::zone_page& zone = get_data().get_book().zone(quest.get_zone_id());
    add_heading(rows(), qtTrId("zone.different-here"));
    add_text_line(qtTrId("zone.different-here"));
    link_table* table = new_table(3);
    add_gathering(table, table_kind::changes, zone, {{qtTrId("table.chance"), zone.shares_of(quest.get_changes())}});
    table->finish();
    rows()->addWidget(table);
}

void quest_details::add_rewards(const user_data::quest_page& quest) {
    link_table* table = new_table(3);
    add_table_head(table, table_kind::rewards, {table_cell::left_head(qtTrId("table.item")), table_cell::head(qtTrId("table.amount")), table_cell::head(qtTrId("table.chance"))});
    for (const user_data::quest_reward& reward : quest.get_rewards()) {
        add_table_heading(table, source_words::reward_name(reward));
        for (const user_data::chance_row& row : reward.get_rows()) {
            add_table_row(table, {item_cell(row.get_item_id()), table_cell::number(source_words::amount(row.get_amount()), row.get_amount()), table_cell::number(source_words::chance(reward, row), source_words::share(reward, row))});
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
    add_table_head(table, table_kind::supplies, {table_cell::left_head(qtTrId("table.item")), table_cell::head(qtTrId("table.amount"))});
    add_table_heading(table, qtTrId("quest.supply-box"));
    for (const user_data::supply_row& row : quest.get_supplies()) {
        add_table_row(table, {item_cell(row.get_item_id()), table_cell::number(source_words::amount(row.get_amount()), row.get_amount())});
    }
    table->finish();
    columns->get_right()->addSpacing(PART_GAP);
    columns->get_right()->addWidget(table);
    columns->get_right()->addStretch(1);
}

void quest_details::fit(const int width) {
    mapped_details::fit(width);
    card->fit(room());
    show_turns();
    column_pair::fit({&*columns, 1}, room());
}
