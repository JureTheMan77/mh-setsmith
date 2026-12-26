#include "key_tips.h"

#include <utility>

#include <QAbstractItemView>
#include <QApplication>
#include <QHelpEvent>
#include <QHoverEvent>
#include <QMouseEvent>
#include <QScreen>
#include <QToolTip>

#include "game_icons.h"
#include "key_tip.h"
#include "owned_state.h"

key_tips::key_tips(QWidget* window) : QObject(window), window(window) {
    qApp->installEventFilter(this);
}

void key_tips::set_game(std::shared_ptr<const user_data::loaded_game> new_game, std::shared_ptr<const game_icons> new_icons) {
    hide_tip();
    game = std::move(new_game);
    icons = std::move(new_icons);
}

void key_tips::set_owned(const owned_state* new_owned) {
    owned = new_owned;
}

bool key_tips::is_ours(const QWidget* widget) const {
    while (widget != nullptr && widget != window) {
        widget = widget->parentWidget();
    }
    return widget != nullptr;
}

std::optional<key_tips::target> key_tips::target_at(QWidget* widget, const QPoint& at) const {
    if (const auto* view = qobject_cast<const QAbstractItemView*>(widget->parentWidget()); view != nullptr && view->viewport() == widget) {
        const QModelIndex index = view->indexAt(at);
        const std::optional<shown_thing> thing = gear_in(index.data(GEAR_ROLE));
        if (!thing) {
            return std::nullopt;
        }
        const QString note = index.data(Qt::ToolTipRole).toString();
        return target{*thing, note.isEmpty() ? view->toolTip() : note, view->visualRect(index)};
    }
    for (const QWidget* each = widget; each != nullptr; each = each->isWindow() ? nullptr : each->parentWidget()) {
        if (const std::optional<shown_thing> thing = gear_shown_by(each)) {
            return target{*thing, each->toolTip(), widget->rect()};
        }
        // a button inside says what it does
        if (!each->toolTip().isEmpty()) {
            return std::nullopt;
        }
    }
    return std::nullopt;
}

bool key_tips::show_tip(QWidget* widget, const QHelpEvent& event) {
    const std::optional<target> found = game != nullptr ? target_at(widget, event.pos()) : std::nullopt;
    if (!found || !key_tip::tells_of(*game, found->thing)) {
        hide_tip();
        return false;
    }
    if (tip != nullptr && over == widget && shown == found->thing) {
        return true;
    }
    hide_tip();
    QToolTip::hideText();
    const QRect screen = widget->screen()->availableGeometry();
    static const user_data::owned_list nothing({}, {}, {}, {});
    tip = new key_tip(game, icons, found->thing, owned != nullptr ? owned->get() : nothing, found->note, screen.size(), widget->window());
    tip->adjustSize();
    tip->move(tip_window::place(event.globalPos(), tip->size(), screen));
    tip->show();
    // a search draws its cards again under the mouse
    connect(widget, &QObject::destroyed, tip, &QWidget::hide);
    over = widget;
    shown = found->thing;
    area = found->area;
    return true;
}

void key_tips::hide_tip() {
    if (tip != nullptr) {
        tip->hide();
        tip->deleteLater();
        tip = nullptr;
    }
    over = nullptr;
    shown.reset();
}

bool key_tips::eventFilter(QObject* watched, QEvent* event) {
    switch (event->type()) {
        case QEvent::ToolTip: {
            auto* widget = qobject_cast<QWidget*>(watched);
            return widget != nullptr && is_ours(widget) && show_tip(widget, *static_cast<QHelpEvent*>(event));
        }
        case QEvent::MouseMove:
            if (tip != nullptr && watched == over && !area.contains(static_cast<QMouseEvent*>(event)->position().toPoint())) {
                hide_tip();
            }
            break;
        case QEvent::HoverMove:
            if (tip != nullptr && watched == over && !area.contains(static_cast<QHoverEvent*>(event)->position().toPoint())) {
                hide_tip();
            }
            break;
        case QEvent::Leave:
        case QEvent::Hide:
            if (tip != nullptr && watched == over) {
                hide_tip();
            }
            break;
        case QEvent::MouseButtonPress:
        case QEvent::KeyPress:
        case QEvent::Wheel:
        case QEvent::WindowDeactivate:
            if (tip != nullptr) {
                hide_tip();
            }
            break;
        default: break;
    }
    return QObject::eventFilter(watched, event);
}
