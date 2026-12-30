#include "weapon_ways_table.h"

#include <algorithm>
#include <utility>

#include <QEvent>
#include <QHeaderView>
#include <QScrollBar>
#include <QStringList>

#include "card_parts.h"
#include "cost_text.h"
#include "rarity_colors.h"
#include "shown_gear.h"
#include "user_data/weapon_paths.h"
#include "way_words.h"

namespace {
    enum column { start, through, how, steps, price, materials, column_count };

    QString materials_tip(const user_data::weapon_way& way) {
        QStringList lines;
        for (const user_data::material_need& need : way.get_materials()) {
            lines.append(need_text(need));
        }
        return lines.join('\n');
    }
}

weapon_ways_table::weapon_ways_table(std::vector<user_data::weapon_way> all, const std::optional<user_data::weapon_path>& taken, const bool counts_missing,
                                     const user_data::loaded_game& game, const game_icons& icons, QWidget* parent)
    : QTreeWidget(parent), ways(std::move(all)) {
    setObjectName("weapon_ways");
    setAccessibleName(qtTrId("ways.ways"));
    setColumnCount(column_count);
    setHeaderLabels({qtTrId("ways.start"), qtTrId("ways.through"), qtTrId("ways.how"), qtTrId("ways.steps"), qtTrId("cost.price"),
                     counts_missing ? qtTrId("ways.missing") : qtTrId("cost.materials")});
    headerItem()->setToolTip(materials, counts_missing ? qtTrId("ways.missing-tip") : qtTrId("ways.materials-tip"));
    setRootIsDecorated(false);
    setAllColumnsShowFocus(true);
    setAlternatingRowColors(true);
    setIconSize(QSize(card_parts::PIECE_ICON, card_parts::PIECE_ICON));
    setSelectionMode(QAbstractItemView::SingleSelection);
    for (const int number : {steps, price, materials}) {
        headerItem()->setTextAlignment(number, Qt::AlignRight | Qt::AlignVCenter);
    }
    for (const user_data::weapon_way& way : ways) {
        const int id = way.get_path().get_chain().at(way.get_path().get_start_index());
        auto* row = new QTreeWidgetItem(this);
        row->setText(start, QString::fromStdString(way.get_start()));
        row->setIcon(start, card_parts::weapon_icon(icons, user_data::weapon_by_id(game.get_weapons(), id).get_class(), rarity_color(game.weapon_rarity_of(id))));
        row->setData(start, GEAR_ROLE, QVariant::fromValue(shown_thing(user_data::gear_ref(user_data::gear_kind::weapon, id))));
        const QString names = QString::fromStdString(way.get_through());
        row->setText(through, QString(names).replace(", ", ",\n"));
        row->setToolTip(through, names);
        row->setText(how, way_words::start_name(game.get_weapons(), id, way.get_path().get_start()));
        row->setText(steps, QString::number(way.get_steps()));
        row->setText(price, way.get_price() ? money_text(*way.get_price()) : QString("?"));
        row->setText(materials, QString::number(counts_missing ? way.count_missing() : static_cast<int>(way.get_materials().size())));
        row->setToolTip(how, row->text(how));
        for (const int number : {steps, price, materials}) {
            row->setToolTip(number, materials_tip(way));
        }
        for (const int number : {steps, price, materials}) {
            row->setTextAlignment(number, Qt::AlignRight | Qt::AlignVCenter);
        }
        if (taken == way.get_path()) {
            setCurrentItem(row);
        }
    }
    setColumnHidden(through, std::ranges::all_of(ways, [](const user_data::weapon_way& way) { return way.get_through().empty(); }));
    // How gives way, Through is all that tells apart the ways from one start; the middle goes, so the chance of a draw stays
    setTextElideMode(Qt::ElideMiddle);
    header()->setStretchLastSection(false);
    header()->setSectionsMovable(false);
    header()->setSectionResizeMode(QHeaderView::ResizeToContents);
    header()->setSectionResizeMode(isColumnHidden(through) ? start : how, QHeaderView::Stretch);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    fit_height();
    connect(this, &QTreeWidget::itemClicked, this, &weapon_ways_table::pick);
    connect(this, &QTreeWidget::itemActivated, this, &weapon_ways_table::pick);
}

void weapon_ways_table::pick(QTreeWidgetItem* item) {
    // a click may activate the row too
    if (!std::exchange(done, true)) {
        Q_EMIT picked(ways.at(static_cast<std::size_t>(indexOfTopLevelItem(item))).get_path());
    }
}

int weapon_ways_table::needed_width() const {
    int width = 2 * frameWidth() + (topLevelItemCount() > most_rows ? verticalScrollBar()->sizeHint().width() : 0);
    for (int one = 0; one < column_count; one++) {
        if (isColumnHidden(one)) {
            continue;
        }
        const int whole = std::max(sizeHintForColumn(one), header()->sectionSizeHint(one));
        // the names of a draw are cut, the others are not
        width += one == how ? std::min(whole, fontMetrics().horizontalAdvance(qtTrId("way.felyne")) + 16) : whole;
    }
    return width;
}

void weapon_ways_table::fit_height() {
    int height = header()->sizeHint().height() + 2 * frameWidth();
    for (int row = 0; row < std::min(topLevelItemCount(), most_rows); row++) {
        height += sizeHintForRow(row);
    }
    setFixedHeight(height);
}

bool weapon_ways_table::event(QEvent* event) {
    // comes here when neither the rows nor the header took it
    if (event->type() == QEvent::Wheel) {
        event->accept();
        return true;
    }
    return QTreeWidget::event(event);
}

void weapon_ways_table::changeEvent(QEvent* event) {
    QTreeWidget::changeEvent(event);
    if (event->type() == QEvent::FontChange || event->type() == QEvent::StyleChange) {
        fit_height();
    }
}
