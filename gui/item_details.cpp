#include "item_details.h"

#include <algorithm>
#include <iterator>
#include <ranges>
#include <utility>

#include <QIcon>
#include <QLocale>
#include <QVBoxLayout>

#include "cost_text.h"
#include "icons.h"
#include "link_table.h"
#include "source_words.h"
#include "way_words.h"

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

item_details::item_details(std::shared_ptr<const reference_data> data_arg, const int item, const user_data::rank_filter filter, QWidget* parent, const zone_view& view)
    : sourced_details(data_arg, {user_data::reference_kind::material, item}, QString::fromStdString(data_arg->get_game().get_descriptions().of_item(item)), parent, view) {
    const user_data::item_facts& facts = get_data().get_book().facts_of(item);
    rows()->addSpacing(PART_GAP);
    std::vector<std::pair<QString, QString>> told{
        {qtTrId("item.rarity"), QString::number(facts.get_rarity())},
        {qtTrId("item.carry"), QString::number(facts.get_carry())},
        {qtTrId("item.sells-for"), money_text(static_cast<std::uint64_t>(facts.get_sell_price()))},
    };
    if (facts.get_pokke_points() > 0) {
        told.emplace_back(qtTrId("item.pokke-points"), QLocale().toString(facts.get_pokke_points()));
    }
    add_facts(rows(), told);
    // what is only combined needs no word on it
    if (!get_data().get_book().sources_of(item).empty() || get_data().get_game().get_combinations().making(item).empty()) {
        add_sources(item, filter);
        add_map(item, filter);
    }
    add_combinations(item);
    add_draws(rows(), get_data().get_game().get_weapons().draws_from(item), true);
    add_uses(item);
    rows()->addStretch(1);
}

void item_details::add_map(const int item, const user_data::rank_filter filter) {
    std::vector<int> zones;
    std::vector<int> only_traded; // with the Veggie Elder, after the others
    const std::vector<user_data::guide_rank> ranks = zone_places::ranks_of_item(get_data().get_book(), item, filter);
    for (const int zone : get_data().get_book().get_zones() | std::views::keys) {
        const zone_places places(share_data(), zone, ranks, {});
        if (places.has(item)) {
            zones.push_back(zone);
        }
        else if (!places.trades_for(item).empty()) {
            only_traded.push_back(zone);
        }
    }
    std::ranges::copy(only_traded, std::back_inserter(zones));
    add_zone_choice(zones, {user_data::reference_kind::material, item}, filter);
}

void item_details::add_combinations(const int item) {
    const user_data::item_combinations& book = get_data().get_game().get_combinations();
    const auto chance_of = [](const item_combination& one) { return table_cell::number(source_words::chance(one.get_chance()), one.get_chance()); };
    const auto show = [this](link_table* table) {
        table->finish();
        rows()->addWidget(table);
    };
    if (const std::vector<item_combination>& made = book.making(item); !made.empty()) {
        add_heading(rows(), qtTrId("tip.combined-from"));
        add_text_line(qtTrId("tip.combined-from"));
        link_table* table = new_table(5);
        table->set_giving({{4, 0}, {2, link_table::LEAST_NAME}, {0, link_table::LEAST_NAME}});
        add_sort_head(table, table_kind::made, {table_cell::left_head(qtTrId("table.item")), table_cell::quiet({}), table_cell::left_head(qtTrId("table.second")), table_cell::head(qtTrId("table.chance")), table_cell::quiet({})});
        for (const item_combination& one : made) {
            QStringList notes;
            if (one.is_alchemy()) {
                notes << qtTrId("tip.alchemy");
            }
            if (one.get_most() > 1) {
                notes << qtTrId("tip.makes").arg(way_words::made_amount(one));
            }
            const table_cell chance = chance_of(one);
            table->add_row({item_cell(one.get_first()), table_cell::quiet(u"+"_s), item_cell(one.get_second()), chance, table_cell::quiet(notes.join(u", "_s))});
            add_text_line(name_of(one.get_first()) + u" + "_s + name_of(one.get_second()) + u", "_s + (notes << chance.get_text()).join(u", "_s));
        }
        show(table);
    }
    const std::vector<item_combination>& used = book.using_item(item);
    if (used.empty()) {
        return;
    }
    add_heading(rows(), qtTrId("tip.combines-with"));
    add_text_line(qtTrId("tip.combines-with"));
    link_table* table = new_table(6);
    table->set_giving({{5, 0}, {2, link_table::LEAST_NAME}, {0, link_table::LEAST_NAME}});
    add_sort_head(table, table_kind::combined,
                  {table_cell::left_head(qtTrId("table.item")), table_cell::quiet({}), table_cell::left_head(qtTrId("table.result")), table_cell::quiet({}), table_cell::head(qtTrId("table.chance")), table_cell::quiet({})});
    for (const item_combination& one : used) {
        const QString amount = one.get_most() > 1 ? u"×%1"_s.arg(way_words::made_amount(one)) : QString();
        const QStringList notes = one.is_alchemy() ? QStringList(qtTrId("tip.alchemy")) : QStringList();
        const table_cell chance = chance_of(one);
        table->add_row({item_cell(one.other_than(item)), table_cell::quiet(u"→"_s), item_cell(one.get_result()), table_cell::number(amount), chance, table_cell::quiet(notes.join(u", "_s))});
        add_text_line(name_of(one.other_than(item)) + u" → "_s + name_of(one.get_result()) + (amount.isEmpty() ? QString() : u" "_s + amount) + u", "_s + (QStringList(notes) << chance.get_text()).join(u", "_s));
    }
    show(table);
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
    // an upgrade shows once the weapon is there, only a forge waits for the key
    const auto needs_key = [&key_for](const user_data::material_use& use) { return use.get_way() != step_kind::upgrade && std::ranges::contains(key_for, use.get_gear()); };
    const table_cell key = table_cell::quiet({}).with_mark(key_mark(devicePixelRatioF())).with_tip(qtTrId("cost.key-material"));
    const bool has_keys = std::ranges::any_of(uses, needs_key);
    link_table* table = new_table(has_keys ? 4 : 3);
    table->set_giving({{has_keys ? 1 : 0, link_table::LEAST_NAME}});
    std::vector head{table_cell::left_head(qtTrId("table.gear")), table_cell::left_head(qtTrId("table.method")), table_cell::head(qtTrId("table.amount"))};
    if (has_keys) {
        head.insert(head.begin(), table_cell::quiet({}));
    }
    add_sort_head(table, table_kind::uses, std::move(head));
    for (const user_data::material_use& use : uses) {
        const auto subject = get_data().get_catalog().of_gear(use.get_gear());
        const QString name = name_of(use.get_gear());
        const QString amount = source_words::amount(use.get_amount());
        std::vector row{subject ? table_cell::link(name, *subject) : table_cell::plain(name), table_cell::quiet(way_name(use.get_way())), table_cell::number(amount, use.get_amount())};
        if (has_keys) {
            row.insert(row.begin(), needs_key(use) ? key : table_cell::quiet({}));
        }
        table->add_row(std::move(row));
        add_text_line((needs_key(use) ? qtTrId("tip.key") + u" "_s : QString()) + QStringList({name, way_name(use.get_way()), amount}).join(u" | "_s));
    }
    table->finish();
    rows()->addWidget(table);
}
