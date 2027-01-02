#include "vendor_details.h"

#include <algorithm>
#include <iterator>
#include <map>
#include <ranges>
#include <set>
#include <string_view>
#include <utility>

#include <QBoxLayout>
#include <QLabel>

#include "card_grid.h"
#include "card_parts.h"
#include "cost_text.h"
#include "detail_choice.h"
#include "felyne_looks.h"
#include "icons.h"
#include "info_card.h"
#include "kitchen_sheets.h"
#include "link_table.h"
#include "meal_chart.h"
#include "ratio_label.h"
#include "source_words.h"
#include "thing_look.h"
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
    constexpr std::string_view MEGA_LUCKY_CAT = "Mega Lucky Cat"; // 0x0886F88C draws the main reward once more

    constexpr qreal TILE_SIZE = 1.6; // of the font
    constexpr int CARD_ICON = 24;
    constexpr int TILE = 130;
    constexpr int FOOD_CARD = 170;
    constexpr int SKILL_CARD = 280;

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
        case vendor::points: add_shop(seller); break;
        case vendor::traveller: add_offers(); break;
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
        add_table_row(table, std::move(row), first ? link_table_model::row_kind::own : link_table_model::row_kind::more);
        first = false;
    }
}

void vendor_details::add_shop(const vendor seller) {
    link_table* table = new_table(4);
    table->set_condition(2);
    add_sort_head(table, table_kind::shop, {table_cell::left_head(qtTrId("table.item")), table_cell::head(qtTrId("vendor.price")), nothing(), nothing()});
    for (const user_data::shop_row& row : vendors().sold_by(seller)) {
        const QString price = seller == vendor::points ? vendor_words::points(row.get_price()) : money_text(static_cast<std::uint64_t>(row.get_price()));
        add_conditional_row(table, {item_cell(row.get_item_id()), table_cell::number(price, row.get_price())}, vendor_words::conditions(get_data().get_book(), row.get_after()));
    }
    table->finish();
    rows()->addWidget(table);
}

void vendor_details::add_offers() {
    using user_data::offer_row;
    const QString when = qtTrId("vendor.one-offer");
    rows()->addWidget(quiet(when));
    add_text_line(when);
    rows()->addSpacing(GAP);
    link_table* table = new_table(1 + offer_row::OFFERS);
    table->setObjectName("offers");
    table->set_gap(link_table::SMALL_GAP);
    // the offer with the extras is the first in the game
    const auto cells_of = [](std::vector<table_cell> cells, const std::function<table_cell(std::size_t offer)>& tell) {
        for (std::size_t column = 1; column <= offer_row::OFFERS; column++) {
            cells.push_back(tell(column % offer_row::OFFERS));
        }
        return cells;
    };
    add_table_head(table, table_kind::offers,
                   cells_of({table_cell::quiet(qtTrId("vendor.offer"))}, [](const std::size_t offer) { return table_cell::head(offer == 0 ? qtTrId("vendor.offer-extra") : QString::number(offer)); }));
    for (const bool with_extras : {false, true}) {
        add_table_row(table, cells_of({table_cell::quiet(with_extras ? qtTrId("vendor.offer-chance-extra") : qtTrId("vendor.offer-chance"))}, [with_extras](const std::size_t offer) { return offer == 0 && !with_extras ? nothing() : table_cell::number(QString::number(offer_row::chance_of_offer(with_extras)) + u"%"_s); }),
                      link_table_model::row_kind::fixed);
    }
    for (const offer_row& row : vendors().get_offers()) {
        add_table_row(table, cells_of({item_cell(row.get_item_id())}, [&row](const std::size_t offer) {
            const std::optional<int>& price = row.get_prices().at(offer);
            return price ? table_cell::number(money_text(static_cast<std::uint64_t>(*price)), *price) : nothing();
        }));
    }
    table->finish();
    rows()->addWidget(table);
}

void vendor_details::add_gifts() {
    link_table* table = new_table(4);
    table->set_condition(2);
    std::optional<user_data::villager> giver;
    for (const user_data::gift_row& row : vendors().get_gifts()) {
        if (giver != row.get_giver()) {
            giver = row.get_giver();
            add_table_heading(table, vendor_words::villager_name(*giver));
        }
        add_conditional_row(table, {item_cell(row.get_item_id()), table_cell::number(source_words::amount(row.get_amount()))}, vendor_words::gift_conditions(get_data().get_book(), row));
    }
    table->finish();
    rows()->addWidget(table);
}

QPixmap vendor_details::draw_item(const std::string& name, const int size, const qreal ratio) const {
    return thing_look(get_data().get_game(), get_data().get_icons(), get_data().get_game().find_item(name).value_or(0)).draw(size, ratio);
}

QWidget* vendor_details::item_icon(const std::string& name, const int size) {
    return new ratio_label([this, name, size](const qreal ratio) { return draw_item(name, size, ratio); }, size, this);
}

info_card* vendor_details::new_card(card_grid* to) {
    auto* card = new info_card(to);
    to->add(card);
    return card;
}

void vendor_details::add_tile(card_grid* to, const QString& value, const QString& words) {
    info_card* card = new_card(to);
    auto* large = static_cast<QLabel*>(text(value));
    QFont font = large->font();
    font.setPointSizeF(font.pointSizeF() * TILE_SIZE);
    font.setBold(true);
    large->setFont(font);
    card->rows()->addWidget(large);
    auto* told = static_cast<QLabel*>(quiet(words));
    told->setWordWrap(true);
    card->rows()->addWidget(told);
    card->rows()->addStretch(1);
    add_text_line(value + u' ' + words);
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
    chosen_grids.clear();
    chart = nullptr;
}

void vendor_details::add_trenya() {
    add_facts(rows(), {{qtTrId("vendor.brings"), qtTrId("vendor.up-to-items").arg(MOST_BROUGHT)}});
    const QString told = qtTrId("vendor.by-points");
    rows()->addSpacing(PART_GAP);
    rows()->addWidget(quiet(told));
    add_group_switch(rows(), {table_kind::trenya}, qtTrId("vendor.group-by-place"));
    add_text_line(told);
    const std::vector<int> costs = vendors().trenya_costs();
    link_table* table = new_table(2 + static_cast<int>(costs.size()));
    table->setObjectName("trenya_items");
    table->set_gap(link_table::SMALL_GAP);
    table->set_group_name(qtTrId("table.place"));
    table->set_giving({{1, 0}, {0, link_table::LEAST_NAME}});
    std::vector names{table_cell::left_head(qtTrId("table.item")), table_cell::head(qtTrId("table.amount"))};
    for (const int cost : costs) {
        names.push_back(table_cell::head(QLocale().toString(cost)));
    }
    add_table_head(table, table_kind::trenya, std::move(names));
    for (int place = 0; const std::string& name : vendors().get_trenya_places()) {
        add_table_heading(table, QString::fromStdString(name));
        add_trenya_place(table, place, costs);
        place++;
    }
    table->finish();
    rows()->addWidget(table);
}

void vendor_details::add_trenya_place(link_table* table, const int place, const std::vector<int>& costs) {
    // by the item, what he brings for each of the prices
    std::map<int, std::vector<std::optional<user_data::trenya_item>>> of_items;
    for (std::size_t cost = 0; cost < costs.size(); cost++) {
        for (const user_data::trenya_item& one : vendors().items_from(place, costs[cost])) {
            of_items.try_emplace(one.get_item_id(), costs.size()).first->second[cost] = one;
        }
    }
    const QString name = QString::fromStdString(vendors().get_trenya_places().at(static_cast<std::size_t>(place)));
    for (const auto& [item, by_cost] : of_items) {
        std::set<int> amounts;
        std::vector<table_cell> chances;
        for (std::size_t cost = 0; cost < costs.size(); cost++) {
            if (!by_cost[cost]) {
                chances.push_back(nothing());
                continue;
            }
            QString tip = name + u", "_s + vendor_words::points(costs[cost]);
            for (const user_data::trenya_row& row : by_cost[cost]->get_rows()) {
                amounts.insert(row.get_amount());
                tip += u'\n' + source_words::amount(row.get_amount()) + u' ' + vendor_words::chance(row.get_chance(), row.get_chance());
            }
            const double chance = by_cost[cost]->get_chance();
            chances.push_back(table_cell::number(vendor_words::chance(chance, chance), chance).with_tip(tip));
        }
        const int least = *amounts.begin();
        const int most = *amounts.rbegin();
        std::vector row{item_cell(item), table_cell::number(source_words::amount(least) + (least == most ? QString() : u"–"_s + QString::number(most)), least, most)};
        std::ranges::move(chances, std::back_inserter(row));
        add_table_row(table, std::move(row));
    }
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
    chosen_rows->addSpacing(PART_GAP);
    columns.emplace(chosen_rows);
    for (const farm_place place : user_data::FARM_PLACES) {
        link_table* table = chance_table(vendor_words::farm_name(place), false);
        table->setObjectName(QString("farm_%1").arg(static_cast<int>(place)));
        if (const std::optional<user_data::unlock_rule> opened = vendors().farm_opened_by(place)) {
            for (const condition_line& line : vendor_words::conditions(get_data().get_book(), opened)) {
                add_table_row(table, {line.when, line.where, nothing()}, link_table_model::row_kind::fixed);
            }
        }
        chance_group given;
        for (const user_data::farm_row& row : vendors().farm_gives(place, stage)) {
            given.lines.push_back({item_cell(row.get_item_id()), row.get_amount(), vendor_words::chance(row.get_least(), row.get_most()), row.get_least(), row.get_most()});
        }
        add_chances(table, {given}, false);
        table->finish();
        columns->add(table);
    }
    columns->fit(room);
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
    chosen_rows->addSpacing(PART_GAP);
    add_heading(chosen_rows, qtTrId("vendor.meals"));
    add_text_line(qtTrId("vendor.meals"));
    for (const user_data::meal_row& meal : cooked.get_meals()) {
        add_text_line(vendor_words::food_name(meal.get_first()) + u" + "_s + vendor_words::food_name(meal.get_second()) + u" | "_s + vendor_words::effects(meal));
    }
    chart = new meal_chart(
        cooked.get_meals(), [this](const user_data::food_kind kind, const int size, const qreal ratio) { return draw_item(felyne_looks::item_of(kind), size, ratio); },
        [this](const user_data::meal_effect effect, const int size, const qreal ratio) {
            const sheet_icon icon = kitchen_sheets::icon_of(get_data().get_game(), effect);
            const auto* element = std::get_if<user_data::weapon_attribute>(&icon);
            return element != nullptr ? attribute_icon(*element, *get_data().get_icons()).pixmap({size, size}, ratio) : draw_item(felyne_looks::item_of(effect), size, ratio);
        },
        [this, &cooked](const user_data::food_kind food) { return kitchen_sheets::of_food(get_data().get_game(), cooked, food); },
        [this, &cooked](const user_data::meal_row& meal, const user_data::food_kind first) { return kitchen_sheets::of_meal(get_data().get_game(), cooked, meal, first); },
        this);
    chart->setObjectName("kitchen_meals");
    chosen_rows->addWidget(chart);
    add_ingredients(cooked);
    fit_chosen();
}

void vendor_details::add_ingredients(const user_data::kitchen_table& cooked) {
    chosen_rows->addSpacing(PART_GAP);
    add_heading(chosen_rows, qtTrId("vendor.ingredients"));
    add_text_line(qtTrId("vendor.ingredients"));
    chosen_rows->addWidget(quiet(qtTrId("vendor.first-cook")));
    add_text_line(qtTrId("vendor.first-cook"));
    std::map<user_data::food_kind, std::vector<const user_data::ingredient_row*>> by_kind;
    for (const user_data::ingredient_row& one : cooked.get_ingredients()) {
        by_kind[one.get_kind()].push_back(&one);
    }
    auto* grid = new card_grid(FOOD_CARD, this);
    grid->setObjectName("kitchen_ingredients");
    for (const auto& [kind, of_kind] : by_kind) {
        info_card* card = new_card(grid);
        show_sheet(card, kitchen_sheets::of_food(get_data().get_game(), cooked, kind));
        auto* head = new QHBoxLayout();
        head->addWidget(item_icon(felyne_looks::item_of(kind), CARD_ICON));
        add_card_title(head, vendor_words::food_name(kind));
        head->addStretch(1);
        card->rows()->addLayout(head);
        for (const user_data::ingredient_row* one : of_kind) {
            const QString name = QString::fromStdString(one->get_name());
            const QString level = qtTrId("owned.level-of").arg(one->get_cook_level());
            auto* line = new QHBoxLayout();
            line->addWidget(text(name));
            line->addStretch(1);
            line->addWidget(quiet(level));
            card->rows()->addLayout(line);
            add_text_line(name + u" | "_s + vendor_words::food_name(kind) + u" | "_s + level);
        }
        card->rows()->addStretch(1);
    }
    chosen_rows->addWidget(grid);
    chosen_grids.push_back(grid);
}

void vendor_details::add_card_title(QBoxLayout* to, const QString& words) {
    auto* title = static_cast<QLabel*>(text(words));
    QFont bold = title->font();
    bold.setBold(true);
    title->setFont(bold);
    title->setWordWrap(true);
    to->addWidget(title, 1);
}

void vendor_details::add_hire() {
    auto* tiles = new card_grid(TILE, this);
    add_tile(tiles, QString::number(MOST_OFFERED), qtTrId("vendor.up-to-felynes"));
    add_tile(tiles, u"1–%1"_s.arg(MOST_LEVEL), qtTrId("vendor.level"));
    add_tile(tiles, money_text(PRICE_OF_A_LEVEL), qtTrId("vendor.hire-price"));
    rows()->addWidget(tiles);
    grids.push_back(tiles);
    const QString heading = qtTrId("reference.hits").arg(qtTrId("vendor.skills")).arg(vendors().get_skills().size());
    add_heading(rows(), heading);
    add_text_line(heading);
    auto* cards = new card_grid(SKILL_CARD, this);
    cards->setObjectName("felyne_skills");
    // the two strengths of a skill have one description
    const auto same = [](const user_data::felyne_skill_row& one, const user_data::felyne_skill_row& next) { return !one.get_description().empty() && one.get_description() == next.get_description(); };
    for (const auto skills : vendors().get_skills() | std::views::chunk_by(same)) {
        QStringList names;
        for (const user_data::felyne_skill_row& skill : skills) {
            names << QString::fromStdString(skill.get_name());
        }
        // the guides of the game leave one out
        const QString description = skills.front().get_name() == MEGA_LUCKY_CAT ? qtTrId("skill.mega-lucky-cat") : QString::fromStdString(skills.front().get_description());
        info_card* card = new_card(cards);
        show_sheet(card, kitchen_sheets::of_skill(get_data().get_game(), felyne_looks::item_of(skills.front().get_name()), names.join(u", "_s), description));
        auto* head = new QHBoxLayout();
        head->addWidget(item_icon(felyne_looks::item_of(skills.front().get_name()), CARD_ICON));
        add_card_title(head, names.join(u", "_s));
        card->rows()->addLayout(head);
        if (!description.isEmpty()) {
            auto* told = static_cast<QLabel*>(quiet(description));
            told->setWordWrap(true);
            card->rows()->addWidget(told);
        }
        card->rows()->addStretch(1);
        add_text_line(description.isEmpty() ? names.join(u", "_s) : names.join(u", "_s) + u" | "_s + description);
    }
    rows()->addWidget(cards);
    grids.push_back(cards);
}

void vendor_details::fit_chosen() {
    if (columns) {
        columns->fit(room);
    }
    if (chart != nullptr) {
        chart->fit(room);
    }
    for (card_grid* grid : chosen_grids) {
        grid->fit(room);
    }
}

void vendor_details::fit(const int width) {
    const QMargins edges = rows()->contentsMargins();
    room = width - edges.left() - edges.right();
    fit_chosen();
    for (card_grid* grid : grids) {
        grid->fit(room);
    }
}
