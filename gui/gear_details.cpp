#include "gear_details.h"

#include <algorithm>
#include <utility>

#include <QGridLayout>
#include <QHBoxLayout>
#include <QVBoxLayout>

#include "gear_stats.h"
#include "user_data/weapon_paths.h"
#include "way_words.h"
#include "weapon_family.h"

using namespace Qt::Literals::StringLiterals;

namespace {
    using user_data::gear_kind;
    using user_data::gear_ref;

    constexpr int STATS_WIDTH = 260;
    constexpr int BETWEEN = 40;
}

gear_details::gear_details(std::shared_ptr<const reference_data> data_arg, const user_data::reference_subject& subject, const gear_ref& gear, const user_data::rank_filter filter, QWidget* parent)
    : sourced_details(data_arg, subject, QString::fromStdString(data_arg->get_game().get_descriptions().of(gear)), parent) {
    rows()->addSpacing(PART_GAP);
    both = new QBoxLayout(QBoxLayout::LeftToRight);
    both->setSpacing(BETWEEN);
    rows()->addLayout(both);
    stats = new gear_stats(get_data().get_game(), get_data().get_icons(), gear, this);
    stats->setMinimumWidth(STATS_WIDTH);
    both->addWidget(stats, 0, Qt::AlignTop);
    for (const QString& line : stats->text_lines()) {
        add_text_line(line);
    }
    ways = new QVBoxLayout();
    ways->setSpacing(ROW_GAP);
    // the amounts stay by their names
    side = new QHBoxLayout();
    side->addLayout(ways);
    side->addStretch(1);
    both->addLayout(side);
    for (const user_data::smithy_recipe& recipe : get_data().get_game().get_smithy().recipes_of(gear)) {
        add_recipe(ways, recipe);
    }
    if (gear.get_kind() == gear_kind::weapon) {
        add_weapon_ways(ways, gear.get_id());
    }
    ways->addStretch(1);
    if (gear.get_kind() == gear_kind::weapon) {
        add_family(gear.get_id());
    }
    // most decorations are only made
    if (const std::optional<int> item = get_data().get_catalog().item_of(subject); item && !get_data().get_book().sources_of(*item).empty()) {
        add_sources(*item, filter);
    }
    rows()->addStretch(1);
}

void gear_details::fit(const int width) {
    const QMargins edges = rows()->contentsMargins();
    const bool beside = edges.left() + stats->sizeHint().expandedTo(stats->minimumSize()).width() + BETWEEN + ways->sizeHint().width() + edges.right() <= width;
    both->setDirection(beside ? QBoxLayout::LeftToRight : QBoxLayout::TopToBottom);
    both->setSpacing(beside ? BETWEEN : PART_GAP);
    both->setStretchFactor(side, beside ? 1 : 0);
}

void gear_details::add_recipe(QBoxLayout* to, const user_data::smithy_recipe& recipe) {
    const QString heading = recipe.get_kind() == data_structures::step_kind::ticket ? qtTrId("tip.forge-with-ticket") : qtTrId("cost.forge");
    add_heading(to, heading);
    add_text_line(heading);
    QString when;
    switch (recipe.get_rule()) {
        case user_data::smithy_rule::always: when = qtTrId("tip.always-available"); break;
        case user_data::smithy_rule::last_quest: when = way_words::after_last_quest(get_data().get_game()); break;
        case user_data::smithy_rule::keys: break;
    }
    if (!when.isEmpty()) {
        to->addWidget(quiet(when));
        add_text_line(when);
    }
    add_materials(to, recipe.get_materials(), recipe.get_keys());
}

void gear_details::add_materials(QBoxLayout* to, const std::vector<data_structures::material_amount>& materials, const std::vector<int>& keys) {
    QGridLayout* grid = add_grid(to, 1);
    for (const data_structures::material_amount& material : materials) {
        const int row = grid->rowCount();
        const bool is_key = std::ranges::contains(keys, material.get_item_id());
        if (is_key) {
            grid->addWidget(key_sign(), row, 0);
        }
        const QString amount = u"×%1"_s.arg(material.get_amount());
        grid->addWidget(link(material.get_item_id()), row, 1, Qt::AlignLeft);
        grid->addWidget(text(amount), row, 2, Qt::AlignRight);
        add_text_line((is_key ? qtTrId("tip.key") + u" "_s : QString()) + QString::fromStdString(material.get_item_name()) + u" "_s + amount);
    }
}

void gear_details::add_weapon_ways(QBoxLayout* to, const int weapon) {
    const user_data::loaded_game& game = get_data().get_game();
    if (const std::optional<user_data::weapon_upgrade_recipe>& upgrade = game.get_smithy().upgrade_to(weapon)) {
        add_heading(to, qtTrId("reference.upgrade-from"));
        QStringList names;
        for (const int from : upgrade->get_from()) {
            to->addWidget(link(gear_ref(gear_kind::weapon, from)), 0, Qt::AlignLeft);
            names << name_of(gear_ref(gear_kind::weapon, from));
        }
        add_text_line(qtTrId("cost.upgrade-from").arg(names.join(u" "_s + qtTrId("common.or") + u" "_s)));
        to->addSpacing(ROW_GAP);
        add_materials(to, upgrade->get_materials(), {});
    }
    const std::optional<data_structures::weapon_draw> draw = game.get_weapons().draw_of(weapon);
    add_draws(to, draw ? std::vector{*draw} : std::vector<data_structures::weapon_draw>(), false);
}

void gear_details::add_family(const int weapon) {
    const reference_data& data = get_data();
    const std::vector<std::vector<int>> chains = data.get_game().get_weapons().chains_to(weapon);
    if (chains.front().size() == 1 && data.get_catalog().upgrades_of(weapon).empty()) {
        return;
    }
    add_heading(rows(), qtTrId("reference.upgrades"));
    add_text_line(qtTrId("reference.upgrades"));
    auto* family = new weapon_family(share_data(), weapon, this);
    connect(family, &weapon_family::clicked, this, [this](const int id) { Q_EMIT link_clicked({user_data::reference_kind::weapon, id}); });
    rows()->addWidget(family);
    for (const auto& [from, to] : family->edges()) {
        add_text_line(name_of(gear_ref(gear_kind::weapon, from)) + u" → "_s + name_of(gear_ref(gear_kind::weapon, to)));
    }
}
