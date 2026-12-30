#include "weapon_family.h"

#include <QMouseEvent>
#include <QScrollBar>

#include "search_session/weapon_tree_layout.h"
#include "weapon_tree_view.h"

weapon_family::weapon_family(const std::shared_ptr<const reference_data>& data, const int weapon, QWidget* parent) : QScrollArea(parent), weapon(weapon) {
    setFrameShape(QFrame::NoFrame);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    // the tree keeps the game as long as it draws it
    tree = new weapon_tree_view({data, &data->get_game()}, data->get_icons(), this);
    const user_data::reference_catalog& catalog = data->get_catalog();
    tree->show_family(user_data::layout_around(data->get_game().get_weapons().chains_to(weapon), [&catalog](const int id) -> const std::vector<int>& { return catalog.upgrades_of(id); }), weapon);
    setWidget(tree);
    tree->setAutoFillBackground(false);
    viewport()->setAutoFillBackground(false);
    setFixedHeight(tree->height());
    connect(horizontalScrollBar(), &QScrollBar::actionTriggered, this, [this] { scrolled = true; });
    connect(tree, &weapon_tree_view::clicked, this, [this](const int id) {
        // the node took the end of the press
        let_go();
        if (id != this->weapon) {
            Q_EMIT clicked(id);
        }
    });
}

const std::vector<std::pair<int, int>>& weapon_family::edges() const {
    return tree->get_edges();
}

void weapon_family::resizeEvent(QResizeEvent* event) {
    QScrollArea::resizeEvent(event);
    const bool wide = tree->width() > width();
    viewport()->setCursor(wide ? Qt::OpenHandCursor : Qt::ArrowCursor);
    setFixedHeight(tree->height() + (wide ? horizontalScrollBar()->sizeHint().height() : 0));
    if (!scrolled) {
        horizontalScrollBar()->setValue(tree->centre_of(weapon) - viewport()->width() / 2);
    }
}

void weapon_family::mousePressEvent(QMouseEvent* event) {
    if (event->button() != Qt::LeftButton || horizontalScrollBar()->maximum() == 0) {
        QScrollArea::mousePressEvent(event);
        return;
    }
    held = event->globalPosition().toPoint().x();
    viewport()->setCursor(Qt::ClosedHandCursor);
}

void weapon_family::mouseMoveEvent(QMouseEvent* event) {
    if (!held) {
        QScrollArea::mouseMoveEvent(event);
        return;
    }
    const int now = event->globalPosition().toPoint().x();
    scrolled = true;
    horizontalScrollBar()->setValue(horizontalScrollBar()->value() + *held - now);
    held = now;
}

void weapon_family::mouseReleaseEvent(QMouseEvent* event) {
    if (!held || event->button() != Qt::LeftButton) {
        QScrollArea::mouseReleaseEvent(event);
        return;
    }
    let_go();
}

void weapon_family::let_go() {
    if (held) {
        held.reset();
        viewport()->setCursor(Qt::OpenHandCursor);
    }
}
