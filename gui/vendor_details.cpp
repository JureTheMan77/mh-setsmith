#include "vendor_details.h"

#include <algorithm>
#include <utility>

#include <QBoxLayout>
#include <QGridLayout>
#include <QLabel>

#include "card_parts.h"
#include "cost_text.h"
#include "detail_choice.h"
#include "link_table.h"
#include "source_words.h"
#include "vendor_words.h"

using namespace Qt::Literals::StringLiterals;

namespace {
    using user_data::farm_place;
    using user_data::vendor;

    // of the code of the game
    constexpr int MOST_OFFERED = 5;
    constexpr int MOST_BROUGHT = 7;
    constexpr int PRICE_OF_A_LEVEL = 500;
    constexpr int MOST_LEVEL = 3;

    table_cell nothing() {
        return table_cell::quiet({});
    }
}

vendor_details::vendor_details(std::shared_ptr<const reference_data> data_arg, const vendor seller, const vendor_choices& choices, QWidget* parent)
    : thing_details(std::move(data_arg), {user_data::reference_kind::vendor, static_cast<int>(seller)}, {}, parent), choices(choices) {
    rows()->addSpacing(PART_GAP);
    switch (seller) {
        case vendor::village_shop:
        case vendor::guild_shop:
        case vendor::traveller:
        case vendor::points: add_shop(seller); break;
        case vendor::trenya: add_trenya(); break;
        case vendor::farm: add_farm(); break;
        case vendor::kitchen: add_kitchen(); break;
        case vendor::hire: add_hire(); break;
        case vendor::gifts: add_gifts(); break;
    }
    rows()->addStretch(1);
    end_text();
}

void vendor_details::add_conditional_row(link_table* table, const std::vector<table_cell>& cells, const std::vector<condition_line>& conditions) {
    bool first = true;
    for (const condition_line& line : conditions) {
        std::vector row = first ? cells : std::vector(cells.size(), nothing());
        row.push_back(line.when);
        row.push_back(line.where);
        add_table_row(table, std::move(row));
        first = false;
    }
}

void vendor_details::add_shop(const vendor seller) {
    link_table* table = new_table(4);
    table->set_condition(2);
    for (const user_data::shop_row& row : vendors().sold_by(seller)) {
        const QString price = seller == vendor::points ? vendor_words::points(row.get_price()) : vendor_words::price(row);
        const std::vector cells{item_cell(row.get_item_id()), table_cell::number(price)};
        if (row.is_sometimes()) {
            add_table_row(table, {cells.front(), cells.back(), table_cell::quiet(qtTrId("vendor.sometimes")), nothing()});
        }
        else {
            add_conditional_row(table, cells, vendor_words::conditions(get_data().get_book(), row.get_after()));
        }
    }
    table->finish();
    rows()->addWidget(table);
}

void vendor_details::add_gifts() {
    link_table* table = new_table(4);
    table->set_condition(2);
    for (const user_data::gift_row& row : vendors().get_gifts()) {
        add_conditional_row(table, {item_cell(row.get_item_id()), table_cell::number(row.get_amount() ? source_words::amount(*row.get_amount()) : QString())}, vendor_words::gift_conditions(get_data().get_book(), row.get_after()));
    }
    table->finish();
    rows()->addWidget(table);
}

detail_choice* vendor_details::add_choice(QBoxLayout* to, const char* name, const QStringList& texts, const int current) {
    auto* box = new detail_choice(this);
    box->setObjectName(name);
    box->addItems(texts);
    box->setCurrentIndex(current);
    to->addWidget(box);
    add_text_line(box->currentText());
    return box;
}

void vendor_details::on_choice(detail_choice* box, const std::function<void(int)>& keep, void (vendor_details::*fill)()) {
    connect(box, &QComboBox::currentIndexChanged, this, [this, keep, fill](const int index) {
        keep(index);
        Q_EMIT choices_changed(choices);
        (this->*fill)();
        chosen->show();
    });
}

void vendor_details::start_chosen() {
    auto* next = new QWidget(this);
    if (chosen != nullptr) {
        chosen->hide();
        chosen->deleteLater();
        delete rows()->replaceWidget(chosen, next);
    }
    else {
        rows()->addWidget(next);
    }
    chosen = next;
    chosen_rows = new QVBoxLayout(chosen);
    chosen_rows->setContentsMargins({});
    columns.reset();
}

void vendor_details::add_trenya() {
    add_facts(rows(), {{qtTrId("vendor.brings"), qtTrId("vendor.up-to-items").arg(MOST_BROUGHT)}});
    auto* bar = new QHBoxLayout();
    QStringList places;
    for (const std::string& place : vendors().get_trenya_places()) {
        places << QString::fromStdString(place);
    }
    detail_choice* place = add_choice(bar, "trenya_place", places, choices.trenya_place);
    QStringList costs;
    for (const int cost : vendors().trenya_costs()) {
        costs << vendor_words::points(cost);
    }
    detail_choice* cost = add_choice(bar, "trenya_cost", costs, choices.trenya_cost);
    bar->addStretch(1);
    rows()->addSpacing(PART_GAP);
    rows()->addLayout(bar);
    on_choice(place, [this](const int index) { choices.trenya_place = index; }, &vendor_details::fill_trenya);
    on_choice(cost, [this](const int index) { choices.trenya_cost = index; }, &vendor_details::fill_trenya);
    fill_trenya();
}

void vendor_details::fill_trenya() {
    start_chosen();
    const std::vector<int> costs = vendors().trenya_costs();
    if (costs.empty()) {
        return;
    }
    link_table* table = new_table(3);
    table->setObjectName("trenya_items");
    for (const user_data::trenya_row& row : vendors().brought_from(choices.trenya_place, costs.at(static_cast<std::size_t>(choices.trenya_cost)))) {
        add_table_row(table, {item_cell(row.get_item_id()), table_cell::number(source_words::amount(row.get_amount())), table_cell::number(vendor_words::chance(row.get_chance(), row.get_chance()))});
    }
    table->finish();
    chosen_rows->addSpacing(GAP);
    chosen_rows->addWidget(table);
}

void vendor_details::add_farm() {
    QStringList stages;
    for (const std::optional<user_data::unlock_rule>& stage : vendors().get_farm_stages()) {
        stages << vendor_words::stage(get_data().get_book(), stage);
    }
    detail_choice* box = add_choice(rows(), "farm_stage", stages, choices.farm_stage.value_or(static_cast<int>(stages.size()) - 1));
    on_choice(box, [this](const int index) { choices.farm_stage = index; }, &vendor_details::fill_farm);
    fill_farm();
}

void vendor_details::fill_farm() {
    start_chosen();
    const std::size_t count = vendors().get_farm_stages().size();
    if (count == 0) {
        return;
    }
    const std::size_t stage = choices.farm_stage ? static_cast<std::size_t>(*choices.farm_stage) : count - 1;
    columns.emplace(chosen_rows);
    for (const farm_place place : user_data::FARM_PLACES) {
        link_table* table = new_table(3);
        table->setObjectName(QString("farm_%1").arg(static_cast<int>(place)));
        add_table_heading(table, vendor_words::farm_name(place));
        for (const user_data::farm_row& row : vendors().farm_gives(place, stage)) {
            add_table_row(table, {item_cell(row.get_item_id()), table_cell::number(source_words::amount(row.get_amount())), table_cell::number(vendor_words::chance(row.get_least(), row.get_most()))});
        }
        table->finish();
        QVBoxLayout* column = place == farm_place::mine || place == farm_place::bugs ? columns->get_left() : columns->get_right();
        column->addSpacing(PART_GAP);
        column->addWidget(table);
    }
    columns->get_left()->addStretch(1);
    columns->get_right()->addStretch(1);
    column_pair::fit({&*columns, 1}, room);
}

void vendor_details::add_kitchen() {
    QStringList cooks;
    for (int count = 1; count <= static_cast<int>(vendors().get_kitchen().size()); count++) {
        cooks << qtTrId("vendor.cooks", count).arg(count);
    }
    detail_choice* box = add_choice(rows(), "kitchen_cooks", cooks, choices.cooks.value_or(static_cast<int>(cooks.size()) - 1));
    on_choice(box, [this](const int index) { choices.cooks = index; }, &vendor_details::fill_kitchen);
    fill_kitchen();
}

void vendor_details::fill_kitchen() {
    start_chosen();
    const std::vector<user_data::kitchen_table>& kitchen = vendors().get_kitchen();
    if (kitchen.empty()) {
        return;
    }
    const user_data::kitchen_table& cooked = choices.cooks ? kitchen.at(static_cast<std::size_t>(*choices.cooks)) : kitchen.back();
    chosen_rows->addSpacing(GAP);
    add_facts(chosen_rows, {{qtTrId("vendor.price"), money_text(static_cast<std::uint64_t>(cooked.get_price()))}});
    columns.emplace(chosen_rows);
    link_table* meals = new_table(2);
    meals->setObjectName("kitchen_meals");
    add_table_heading(meals, qtTrId("vendor.meals"));
    for (const user_data::meal_row& meal : cooked.get_meals()) {
        add_table_row(meals, {table_cell::plain(vendor_words::food_name(meal.get_first()) + u" + "_s + vendor_words::food_name(meal.get_second())), table_cell::plain(vendor_words::effects(meal))});
    }
    meals->finish();
    columns->get_left()->addSpacing(PART_GAP);
    columns->get_left()->addWidget(meals);
    columns->get_left()->addStretch(1);
    link_table* food = new_table(3);
    food->setObjectName("kitchen_ingredients");
    add_table_heading(food, qtTrId("vendor.ingredients"));
    add_table_row(food, {nothing(), nothing(), table_cell::head(qtTrId("vendor.first-cook"))});
    for (const user_data::ingredient_row& one : cooked.get_ingredients()) {
        add_table_row(food, {table_cell::plain(QString::fromStdString(one.get_name())), table_cell::quiet(vendor_words::food_name(one.get_kind())), table_cell::number(qtTrId("owned.level-of").arg(one.get_cook_level()))});
    }
    food->finish();
    columns->get_right()->addSpacing(PART_GAP);
    columns->get_right()->addWidget(food);
    columns->get_right()->addStretch(1);
    column_pair::fit({&*columns, 1}, room);
}

void vendor_details::add_hire() {
    add_facts(rows(), {
        {qtTrId("vendor.offers"), qtTrId("vendor.up-to-felynes").arg(MOST_OFFERED)},
        {qtTrId("vendor.level"), u"1–%1"_s.arg(MOST_LEVEL)},
        {qtTrId("vendor.price"), qtTrId("vendor.hire-price").arg(money_text(PRICE_OF_A_LEVEL))},
    });
    const QString heading = qtTrId("reference.hits").arg(qtTrId("vendor.skills")).arg(vendors().get_skills().size());
    add_heading(rows(), heading);
    add_text_line(heading);
    QGridLayout* grid = add_grid(rows(), 1);
    for (const user_data::felyne_skill_row& skill : vendors().get_skills()) {
        const QString name = QString::fromStdString(skill.get_name());
        const QString description = QString::fromStdString(skill.get_description());
        const int row = grid->rowCount();
        grid->addWidget(text(name), row, 0, Qt::AlignLeft | Qt::AlignTop);
        auto* told = static_cast<QLabel*>(quiet(description));
        told->setWordWrap(true);
        grid->addWidget(told, row, 1);
        add_text_line(description.isEmpty() ? name : name + u" | "_s + description);
    }
}

void vendor_details::fit(const int width) {
    const QMargins edges = rows()->contentsMargins();
    room = width - edges.left() - edges.right();
    if (columns) {
        column_pair::fit({&*columns, 1}, room);
    }
}
