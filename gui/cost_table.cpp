#include "cost_table.h"

#include <algorithm>
#include <cstddef>
#include <ranges>
#include <set>
#include <utility>
#include <vector>

#include <QCheckBox>
#include <QComboBox>
#include <QFrame>
#include <QGridLayout>
#include <QLabel>
#include <QVBoxLayout>

#include "cost_text.h"
#include "have_label.h"
#include "material_item.h"
#include "search_session/key_items.h"
#include "shown_gear.h"
#include "way_words.h"

using namespace Qt::Literals::StringLiterals;

namespace {
    QLabel* cell(const QString& text, QWidget* parent, const bool muted = false) {
        auto* label = new QLabel(text, parent);
        label->setTextFormat(Qt::PlainText);
        if (muted) {
            label->setProperty("muted", true);
        }
        return label;
    }

    QString row_name(const user_data::cost_row& row) {
        const QString name = QString::fromStdString(row.get_name());
        const int missing = row.get_need() - row.get_have();
        return row.get_kind() == user_data::cost_row_kind::decoration && missing > 0 ? u"%1× %2"_s.arg(missing).arg(name) : name;
    }

    user_data::gear_kind gear_kind_of(const user_data::cost_row_kind kind) {
        switch (kind) {
            case user_data::cost_row_kind::piece: return user_data::gear_kind::piece;
            case user_data::cost_row_kind::decoration: return user_data::gear_kind::decoration;
            case user_data::cost_row_kind::weapon: break;
        }
        return user_data::gear_kind::weapon;
    }

    QString way_object_name(const user_data::cost_row& row) {
        switch (row.get_kind()) {
            case user_data::cost_row_kind::piece:
                return u"way_piece_%1"_s.arg(row.get_id());
            case user_data::cost_row_kind::decoration:
                return u"way_decoration_%1"_s.arg(row.get_id());
            case user_data::cost_row_kind::weapon:
                break;
        }
        return "way_weapon";
    }
}

cost_table::cost_table(const user_data::set_cost& cost, const std::shared_ptr<const user_data::loaded_game>& game, const std::shared_ptr<const game_icons>& icons,
                       way_chosen on_way, have_changed on_have, const count_changed& on_material, const count_changed& on_decoration, QWidget* parent)
    : QWidget(parent) {
    setObjectName("cost_table");
    auto* grid = new QGridLayout(this);
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setHorizontalSpacing(12);
    grid->setVerticalSpacing(4);
    grid->setColumnStretch(4, 1);
    const QStringList heads = {qtTrId("cost.have"), "", qtTrId("cost.way"), qtTrId("cost.forge"), qtTrId("cost.materials"), qtTrId("cost.level"), qtTrId("cost.price"), qtTrId("stat.defence")};
    for (int column = 0; column < heads.size(); column++) {
        grid->addWidget(cell(heads.at(column), this, true), 0, column);
    }
    int line = 1;
    for (const user_data::cost_row& row : cost.get_rows()) {
        if (line > 1) {
            auto* rule = new QFrame(this);
            rule->setObjectName("cost_table_rule");
            rule->setFixedHeight(1);
            grid->addWidget(rule, line, 0, 1, static_cast<int>(heads.size()));
            line++;
        }
        QStringList parts;
        if (row.get_kind() == user_data::cost_row_kind::decoration) {
            const QString have = u"%1/%2"_s.arg(row.get_have()).arg(row.get_need());
            if (on_decoration) {
                auto* count = new have_label(have, QString(), row.get_have(), row.get_need(), row.get_attached(), this);
                count->setAccessibleName(qtTrId("cost.have") + " " + QString::fromStdString(row.get_name()) + " " + have);
                connect(count, &have_label::have_changed, this, [on_decoration, name = row.get_name()](const int changed) { on_decoration(name, changed); });
                grid->addWidget(count, line, 0, Qt::AlignTop);
            }
            else {
                grid->addWidget(cell(have, this, true), line, 0, Qt::AlignTop);
            }
            parts.append(have);
        }
        else {
            auto* box = new QCheckBox(this);
            box->setChecked(row.is_owned());
            box->setAccessibleName(qtTrId("cost.have") + " " + QString::fromStdString(row.get_name()));
            box->setEnabled(on_have != nullptr);
            connect(box, &QCheckBox::toggled, this, [on_have, row](const bool checked) { on_have(row, checked); });
            grid->addWidget(box, line, 0, Qt::AlignTop);
            parts.append(row.is_owned() ? "have" : "-");
        }
        QLabel* name = cell(row_name(row), this);
        show_gear(name, user_data::gear_ref(gear_kind_of(row.get_kind()), row.get_id()));
        grid->addWidget(name, line, 1, Qt::AlignTop);
        parts.append(row_name(row));

        const std::vector<user_data::cost_option>& options = row.get_options();
        // the way of a weapon is chosen beside its tree
        if (options.size() > 1 && row.get_kind() != user_data::cost_row_kind::weapon) {
            auto* way = new QComboBox(this);
            way->setObjectName(way_object_name(row));
            for (std::size_t index = 0; index < options.size(); index++) {
                way->addItem(way_words::option_name(game->get_weapons(), row, index));
            }
            way->setCurrentIndex(static_cast<int>(row.get_chosen().value_or(0)));
            connect(way, &QComboBox::currentIndexChanged, this, [on_way, row](const int index) {
                if (index >= 0) {
                    on_way(row, row.get_options().at(static_cast<std::size_t>(index)).get_way());
                }
            });
            grid->addWidget(way, line, 2, Qt::AlignTop);
            parts.append(way->currentText());
        }
        else {
            const QString way = row.get_chosen() ? way_words::option_name(game->get_weapons(), row, *row.get_chosen()) : u"–"_s;
            grid->addWidget(cell(way, this, !row.get_chosen()), line, 2, Qt::AlignTop);
            parts.append(way);
        }

        const QString price = row.is_owned() || (row.get_kind() == user_data::cost_row_kind::decoration && row.get_have() >= row.get_need())
            ? u"–"_s
            : row.get_price() ? money_text(*row.get_price()) : u"?"_s;
        QLabel* price_label = cell(price, this);
        price_label->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        grid->addWidget(price_label, line, 3, Qt::AlignTop);
        parts.append(price);

        // a row's need is part of the set's, so only the summary marks what is enough
        auto* materials = new QWidget(this);
        materials->setObjectName("row_materials");
        auto* list = new QVBoxLayout(materials);
        list->setContentsMargins(0, 0, 0, 0);
        list->setSpacing(1);
        if (row.get_materials().empty()) {
            list->addWidget(cell("–", materials, true));
        }
        const std::set<int> keys = user_data::key_items_of(row, game->get_smithy(), game->get_weapons());
        for (const user_data::material_need& material : row.get_materials()) {
            list->addWidget(material_item(material, game, icons, false, keys.contains(material.get_item_id()), on_material, materials));
        }
        grid->addWidget(materials, line, 4, Qt::AlignTop);
        parts.append(needs_text(row.get_materials(), false));

        QString level = "–";
        QString upgrade_price = "–";
        QString defence = "–";
        // a paid step: an armor upgrade or a bowgun refit with a price
        bool upgraded = false;
        if (row.get_upgrade()) {
            upgraded = true;
            const data_structures::armor_upgrade& steps = *row.get_upgrade();
            level = u"%1 → %2"_s.arg(row.get_level()).arg(steps.get_steps().back().get_level());
            upgrade_price = money_text(steps.get_total_price());
            defence = u"%1 → %2"_s.arg(steps.get_defence()).arg(steps.get_max_defence());
        }
        else if (row.get_kind() == user_data::cost_row_kind::piece) {
            level = QString::number(row.get_level());
        }
        else if (const std::optional<user_data::bowgun_upgrade>& refit = row.get_refit()) {
            // the game shows stage s as Mod s + 1
            if (refit->get_price() == 0) {
                level = qtTrId("stat.mod").arg(refit->get_to().get_stage() + 1);
            }
            else {
                level = qtTrId("stat.mod-to").arg(refit->get_from().get_stage() + 1).arg(refit->get_to().get_stage() + 1);
                upgrade_price = money_text(refit->get_price());
                upgraded = true;
            }
        }
        grid->addWidget(cell(level, this, !upgraded), line, 5, Qt::AlignTop);
        QLabel* upgrade_price_label = cell(upgrade_price, this, !upgraded);
        upgrade_price_label->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        grid->addWidget(upgrade_price_label, line, 6, Qt::AlignTop);
        grid->addWidget(cell(defence, this, !row.get_upgrade()), line, 7, Qt::AlignTop);
        parts.append(level);
        parts.append(upgrade_price);
        parts.append(defence);
        // the first line of every cell is as high as the highest, so that their middles meet
        std::vector<QWidget*> firsts;
        for (int column = 0; column < heads.size(); column++) {
            QWidget* widget = grid->itemAtPosition(line, column)->widget();
            firsts.push_back(widget == materials ? list->itemAt(0)->widget() : widget);
        }
        const int band = std::ranges::max(firsts | std::views::transform([](const QWidget* widget) { return widget->sizeHint().height(); }));
        for (QWidget* widget : firsts) {
            widget->setMinimumHeight(band);
        }
        lines.append(parts.join(" | "));
        line++;
    }
}
