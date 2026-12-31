#include "item_details.h"

#include <algorithm>
#include <optional>
#include <set>
#include <utility>

#include <QGridLayout>
#include <QVBoxLayout>

#include "cost_text.h"
#include "creature_words.h"
#include "link_table.h"
#include "rank_words.h"
#include "source_words.h"
#include "way_words.h"
#include "zone_words.h"

using namespace Qt::Literals::StringLiterals;

namespace {
    using data_structures::step_kind;
    using user_data::item_combination;

    QString way_name(const step_kind way) {
        switch (way) {
            case step_kind::ticket: return qtTrId("tip.forge-with-ticket");
            case step_kind::upgrade: return qtTrId("cost.upgrade");
            default: return qtTrId("cost.forge");
        }
    }
}

item_details::item_details(std::shared_ptr<const reference_data> data_arg, const int item, const user_data::rank_filter filter, QWidget* parent)
    : thing_details(data_arg, {user_data::reference_kind::material, item}, QString::fromStdString(data_arg->get_game().get_descriptions().of_item(item)), parent) {
    const user_data::item_facts& facts = get_data().get_book().facts_of(item);
    rows()->addSpacing(PART_GAP);
    add_facts(rows(), {
        {qtTrId("item.rarity"), QString::number(facts.get_rarity())},
        {qtTrId("item.carry"), QString::number(facts.get_carry())},
        {qtTrId("item.sells-for"), money_text(static_cast<std::uint64_t>(facts.get_sell_price()))},
    });
    add_sources(item, filter);
    add_combinations(item);
    add_draws(rows(), get_data().get_game().get_weapons().draws_from(item), true);
    add_uses(item);
    rows()->addStretch(1);
}

void item_details::add_sources(const int item, const user_data::rank_filter filter) {
    const std::vector<user_data::material_source>& all = get_data().get_book().sources_of(item);
    std::vector<const user_data::material_source*> shown;
    for (const user_data::material_source& one : all) {
        if (user_data::shows(filter, one.get_rank())) {
            shown.push_back(&one);
        }
    }
    const bool is_combined = !get_data().get_game().get_combinations().making(item).empty();
    if (all.empty() && is_combined) {
        return;
    }
    const QString heading = shown.empty() ? qtTrId("source.heading") : qtTrId("reference.hits").arg(qtTrId("source.heading")).arg(shown.size());
    add_heading(rows(), heading);
    add_text_line(heading);
    if (shown.empty()) {
        const QString none = all.empty() ? qtTrId("source.none") : qtTrId("reference.none-in-rank");
        rows()->addWidget(quiet(none));
        add_text_line(none);
        return;
    }
    link_table* table = new_table(5);
    std::optional<user_data::source_way> way;
    for (const user_data::material_source* one : shown) {
        if (way != one->get_way()) {
            way = one->get_way();
            const auto count = std::ranges::count(shown, *way, &user_data::material_source::get_way);
            add_table_heading(table, qtTrId("reference.hits").arg(source_words::way_name(*way)).arg(count));
        }
        const source_line told = line_of(item, *one);
        add_table_row(table, {table_cell::link(told.name, one->get_from()), table_cell::quiet(told.place), table_cell::quiet(told.note),
                              table_cell::number(source_words::amount(one->get_amount())), table_cell::number(told.chance)});
    }
    table->finish();
    rows()->addWidget(table);
}

item_details::source_line item_details::line_of(const int item, const user_data::material_source& source) const {
    const user_data::reference_book& book = get_data().get_book();
    const int id = source.get_from().get_id();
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
        return {QString::fromStdString(zone.get_name()), rank_words::rank_name(*source.get_rank()), zone_words::areas(zone, areas), all ? zone_words::chance(*all) : QString()};
    }
    const QString chance = source.get_chance() ? source_words::chance(*source.get_chance()) : QString();
    const auto detail = static_cast<std::size_t>(source.get_detail());
    if (source.get_from().get_kind() == user_data::reference_kind::quest) {
        const user_data::quest_page& quest = book.quest(id);
        return {QString::fromStdString(quest.get_texts().get_name()), rank_words::place(quest.get_sign()),
                source.get_way() == user_data::source_way::reward ? source_words::reward_note(quest.get_rewards().at(detail)) : QString(), chance};
    }
    const user_data::creature_page& creature = book.creature(id);
    return {QString::fromStdString(creature.get_name()), source.get_rank() ? rank_words::rank_name(*source.get_rank()) : QString(), creature_words::gain_note(id, creature, creature.get_gains().at(detail)), chance};
}

void item_details::add_combinations(const int item) {
    const user_data::item_combinations& book = get_data().get_game().get_combinations();
    const auto add_end = [this](QGridLayout* grid, const int row, const int column, const QStringList& notes, const item_combination& one) {
        const QString chance = u"%1%"_s.arg(one.get_chance());
        grid->addWidget(text(chance), row, column, Qt::AlignRight);
        grid->addWidget(quiet(notes.join(u", "_s)), row, column + 1);
        return chance;
    };
    if (const std::vector<item_combination>& made = book.making(item); !made.empty()) {
        add_heading(rows(), qtTrId("tip.combined-from"));
        add_text_line(qtTrId("tip.combined-from"));
        QGridLayout* grid = add_grid(rows(), 4);
        for (const item_combination& one : made) {
            QStringList notes;
            if (one.is_alchemy()) {
                notes << qtTrId("tip.alchemy");
            }
            if (one.get_most() > 1) {
                notes << qtTrId("tip.makes").arg(way_words::made_amount(one));
            }
            const int row = grid->rowCount();
            grid->addWidget(link(one.get_first()), row, 0, Qt::AlignLeft);
            grid->addWidget(quiet(u"+"_s), row, 1);
            grid->addWidget(link(one.get_second()), row, 2, Qt::AlignLeft);
            const QString chance = add_end(grid, row, 3, notes, one);
            add_text_line(name_of(one.get_first()) + u" + "_s + name_of(one.get_second()) + u", "_s + (notes << chance).join(u", "_s));
        }
    }
    const std::vector<item_combination>& used = book.using_item(item);
    if (used.empty()) {
        return;
    }
    add_heading(rows(), qtTrId("tip.combines-with"));
    add_text_line(qtTrId("tip.combines-with"));
    QGridLayout* grid = add_grid(rows(), 5);
    for (const item_combination& one : used) {
        const QString amount = one.get_most() > 1 ? u" ×%1"_s.arg(way_words::made_amount(one)) : QString();
        const QStringList notes = one.is_alchemy() ? QStringList(qtTrId("tip.alchemy")) : QStringList();
        const int row = grid->rowCount();
        grid->addWidget(link(one.other_than(item)), row, 0, Qt::AlignLeft);
        grid->addWidget(quiet(u"→"_s), row, 1);
        grid->addWidget(link(one.get_result()), row, 2, Qt::AlignLeft);
        grid->addWidget(text(amount.trimmed()), row, 3);
        const QString chance = add_end(grid, row, 4, notes, one);
        add_text_line(name_of(one.other_than(item)) + u" → "_s + name_of(one.get_result()) + amount + u", "_s + (QStringList(notes) << chance).join(u", "_s));
    }
}

void item_details::add_uses(const int item) {
    const user_data::smithy_book& smithy = get_data().get_game().get_smithy();
    const std::vector<user_data::material_use>& uses = get_data().get_catalog().uses_of(item);
    const bool for_levels = smithy.uses_of(item).is_for_armor_upgrades();
    if (uses.empty() && !for_levels) {
        return;
    }
    const QString heading = uses.empty() ? qtTrId("reference.used-for") : qtTrId("reference.hits").arg(qtTrId("reference.used-for")).arg(uses.size());
    add_heading(rows(), heading);
    add_text_line(heading);
    if (for_levels) {
        rows()->addWidget(text(qtTrId("reference.armor-upgrades")));
        add_text_line(qtTrId("reference.armor-upgrades"));
    }
    if (uses.empty()) {
        return;
    }
    const std::vector<user_data::gear_ref>& key_for = smithy.key_for(item);
    QGridLayout* grid = add_grid(rows(), 4);
    for (const user_data::material_use& use : uses) {
        const int row = grid->rowCount();
        // an upgrade shows once the weapon is there, only a forge waits for the key
        const bool is_key = use.get_way() != step_kind::upgrade && std::ranges::contains(key_for, use.get_gear());
        if (is_key) {
            grid->addWidget(key_sign(), row, 0);
        }
        const QString amount = u"×%1"_s.arg(use.get_amount());
        grid->addWidget(link(use.get_gear()), row, 1, Qt::AlignLeft);
        grid->addWidget(quiet(way_name(use.get_way())), row, 2);
        grid->addWidget(text(amount), row, 3, Qt::AlignRight);
        add_text_line((is_key ? qtTrId("tip.key") + u" "_s : QString()) + QStringList({name_of(use.get_gear()), way_name(use.get_way()), amount}).join(u" | "_s));
    }
}
