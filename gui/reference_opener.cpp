#include "reference_opener.h"

#include <utility>

#include <QAbstractItemView>
#include <QAbstractSpinBox>
#include <QApplication>
#include <QContextMenuEvent>
#include <QLineEdit>
#include <QMenu>
#include <QMouseEvent>

reference_opener::reference_opener(QWidget* window, const QWidget* page, std::function<bool(const shown_thing&)> knows)
    : QObject(window), window(window), page(page), knows(std::move(knows)) {
    qApp->installEventFilter(this);
}

std::optional<shown_thing> reference_opener::thing_at(const QWidget* widget, const QPoint& at) const {
    if (widget->window() != window || widget == page || page->isAncestorOf(widget)) {
        return std::nullopt;
    }
    std::optional<shown_thing> found;
    if (const auto* view = qobject_cast<const QAbstractItemView*>(widget->parentWidget()); view != nullptr && view->viewport() == widget) {
        found = gear_in(view->indexAt(at).data(GEAR_ROLE));
    }
    for (const QWidget* each = widget; !found && each != nullptr; each = each->isWindow() ? nullptr : each->parentWidget()) {
        found = gear_shown_by(each);
    }
    return found && knows(*found) ? found : std::nullopt;
}

bool reference_opener::take_press(const QWidget* widget, const QMouseEvent& event) {
    opened = false;
    doubled = false;
    chosen.reset();
    if (event.button() != Qt::LeftButton || !event.modifiers().testFlag(Qt::ShiftModifier)) {
        return false;
    }
    chosen = thing_at(widget, event.position().toPoint());
    pressed = widget;
    return chosen.has_value();
}

bool reference_opener::take_release(const QWidget* widget, const QMouseEvent& event) {
    if (event.button() == Qt::LeftButton && std::exchange(doubled, false)) {
        return true;
    }
    if (!chosen || event.button() != Qt::LeftButton) {
        return false;
    }
    const std::optional<shown_thing> thing = std::exchange(chosen, std::nullopt);
    if (pressed != widget) {
        return false;
    }
    if (widget->rect().contains(event.position().toPoint())) {
        opened = true;
        // the widget may go with what the page does, so its event ends first
        QMetaObject::invokeMethod(this, [this, thing] { Q_EMIT requested(*thing); }, Qt::QueuedConnection);
    }
    return true;
}

void reference_opener::offer(const shown_thing& thing, const QPoint& cursor) {
    auto* menu = new QMenu(window);
    menu->setAttribute(Qt::WA_DeleteOnClose);
    connect(menu->addAction(qtTrId("reference.show")), &QAction::triggered, this, [this, thing] { Q_EMIT requested(thing); });
    menu->popup(cursor);
}

bool reference_opener::eventFilter(QObject* watched, QEvent* event) {
    const auto* widget = qobject_cast<const QWidget*>(watched);
    if (widget == nullptr) {
        return QObject::eventFilter(watched, event);
    }
    switch (event->type()) {
        case QEvent::MouseButtonPress:
            if (take_press(widget, *static_cast<QMouseEvent*>(event))) {
                event->accept();
                return true;
            }
            break;
        case QEvent::MouseButtonRelease:
            if (take_release(widget, *static_cast<QMouseEvent*>(event))) {
                event->accept();
                return true;
            }
            break;
        case QEvent::MouseButtonDblClick:
            if (std::exchange(opened, false) && widget->window() == window) {
                doubled = true;
                event->accept();
                return true;
            }
            break;
        case QEvent::ContextMenu: {
            const auto* menu = static_cast<QContextMenuEvent*>(event);
            // a field for text has a menu of its own
            const bool field = qobject_cast<const QLineEdit*>(widget) != nullptr || qobject_cast<const QAbstractSpinBox*>(widget) != nullptr;
            if (menu->reason() != QContextMenuEvent::Mouse || field) {
                break;
            }
            if (const std::optional<shown_thing> thing = thing_at(widget, menu->pos())) {
                offer(*thing, menu->globalPos());
                event->accept();
                return true;
            }
            break;
        }
        default: break;
    }
    return QObject::eventFilter(watched, event);
}
