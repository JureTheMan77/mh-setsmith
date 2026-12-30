#include "fight_grid.h"

#include <algorithm>
#include <ranges>
#include <utility>

#include <QEvent>
#include <QScrollArea>
#include <QScrollBar>
#include <QVBoxLayout>

#include "card_colours.h"
#include "flow_layout.h"
#include "monster_tile.h"
#include "tinted_label.h"

namespace {
    constexpr int GAP = 4;
}

fight_grid::fight_grid(QWidget* parent) : QWidget(parent), note(new tinted_label(qtTrId("fights.grid"), muted_colour, this)), scroll(new QScrollArea(this)) {
    // the sets take the rest
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    note->setObjectName("fight_note");
    layout->addWidget(note);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    layout->addWidget(scroll, 1);
}

void fight_grid::set_monsters(const user_data::monster_list& monsters, const std::shared_ptr<const game_icons>& icons) {
    tiles.clear();
    tiles_area = new QWidget(scroll);
    rows = new flow_layout(GAP, tiles_area);
    rows->setContentsMargins(0, 0, 0, 0);
    for (const user_data::target& one : monsters.get()) {
        const std::string& name = one.get_name();
        auto* tile = new monster_tile(QString::fromStdString(name), one.get_icon(), icons, tiles_area);
        connect(tile, &monster_tile::clicked, this, [this, tile, name] {
            if (tile->get_status() == monster_tile::status::waiting) {
                Q_EMIT clicked(name);
            }
        });
        rows->addWidget(tile);
        tiles.emplace(name, tile);
    }
    // the old one goes with its tiles
    scroll->setWidget(tiles_area);
    fit();
}

void fight_grid::show_view(const user_data::monster_list& monsters, const fight_view& view) {
    using status = monster_tile::status;
    for (const user_data::target& one : monsters.get()) {
        const auto found = tiles.find(one.get_name());
        if (found == tiles.end()) {
            continue;
        }
        if (one.is_simulated()) {
            found->second->show_status(status::done);
        }
        else if (const auto failed = view.failed.find(one.get_name()); failed != view.failed.end()) {
            found->second->show_status(status::failed, 0, QString::fromStdString(failed->second));
        }
        else if (view.state == fight_state::running && view.monster == one.get_name()) {
            found->second->show_status(status::running, view.pieces > 0 ? static_cast<double>(view.piece) / view.pieces : 0);
        }
        else {
            found->second->show_status(status::waiting);
        }
    }
}

void fight_grid::fit() {
    if (tiles.empty()) {
        return;
    }
    const int width = this->width() - scroll->verticalScrollBar()->sizeHint().width();
    const int in_row = std::max(1, (width + GAP) / (tiles.begin()->second->least_width() + GAP));
    const int each = (width + GAP) / in_row - GAP;
    for (monster_tile* tile : tiles | std::views::values) {
        tile->set_width(each);
    }
    const int row_count = (static_cast<int>(tiles.size()) + in_row - 1) / in_row;
    whole_height = row_count * (tiles.begin()->second->sizeHint().height() + GAP) - GAP;
    updateGeometry();
}

QSize fight_grid::sizeHint() const {
    return {minimumSizeHint().width(), note->sizeHint().height() + layout()->spacing() + std::min(whole_height, window()->height() * 2 / 5)};
}

QSize fight_grid::minimumSizeHint() const {
    const int row = tiles.empty() ? 0 : tiles.begin()->second->sizeHint().height();
    return {note->minimumSizeHint().width(), note->sizeHint().height() + layout()->spacing() + row};
}

void fight_grid::resizeEvent(QResizeEvent* event) {
    QWidget::resizeEvent(event);
    fit();
}

void fight_grid::showEvent(QShowEvent* event) {
    QWidget::showEvent(event);
    window()->installEventFilter(this);
    fit();
}

bool fight_grid::eventFilter(QObject* watched, QEvent* event) {
    if (watched == window() && event->type() == QEvent::Resize) {
        fit();
    }
    return QWidget::eventFilter(watched, event);
}
