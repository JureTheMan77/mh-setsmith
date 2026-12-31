#include "window_tips.h"

#include <algorithm>
#include <utility>

#include <QAbstractItemView>
#include <QApplication>
#include <QHeaderView>
#include <QHelpEvent>
#include <QHoverEvent>
#include <QMouseEvent>
#include <QScreen>
#include <QToolTip>
#include <QWindow>

#include "damage_tip.h"
#include "game_icons.h"
#include "thing_tip.h"
#include "owned_state.h"
#include "plain_tip.h"
#include "sheet_source.h"
#include "sheet_tip.h"
#include "song_tip.h"

namespace {
    // below the last row
    QRect empty_part(const QAbstractItemView& view) {
        QRect out = view.viewport()->rect();
        if (const int rows = view.model() != nullptr ? view.model()->rowCount(view.rootIndex()) : 0; rows > 0) {
            out.setTop(std::max(out.top(), view.visualRect(view.model()->index(rows - 1, 0, view.rootIndex())).bottom() + 1));
        }
        return out;
    }
}

window_tips::window_tips(QWidget* window) : QObject(window), window(window) {
    qApp->installEventFilter(this);
}

void window_tips::set_game(std::shared_ptr<const user_data::loaded_game> new_game, std::shared_ptr<const game_icons> new_icons) {
    hide_tip();
    close_pinned(nullptr);
    game = std::move(new_game);
    icons = std::move(new_icons);
}

void window_tips::set_owned(const owned_state* new_owned) {
    owned = new_owned;
}

bool window_tips::is_ours(const QWidget* widget) const {
    while (widget != nullptr && widget != window) {
        widget = widget->parentWidget();
    }
    return widget != nullptr;
}

bool window_tips::is_tip(const QObject* watched) {
    if (const auto* widget = qobject_cast<const QWidget*>(watched)) {
        return qobject_cast<const tip_window*>(widget->window()) != nullptr;
    }
    // the native window sees the events first
    if (watched->isWindowType()) {
        for (const QWidget* widget : QApplication::topLevelWidgets()) {
            if (widget->windowHandle() == watched) {
                return qobject_cast<const tip_window*>(widget) != nullptr;
            }
        }
    }
    return false;
}

std::optional<window_tips::target> window_tips::target_of(const std::optional<shown_thing>& thing, const std::optional<shown_damage>& damage, const std::optional<shown_songs>& songs,
                                                          const QString& text, const QRect& place) const {
    if (thing && game != nullptr && thing_tip::tells_of(*game, *thing)) {
        return target{*thing, text, place};
    }
    if (damage) {
        return target{*damage, QString(), place};
    }
    if (songs) {
        return target{*songs, QString(), place};
    }
    return text.isEmpty() ? std::nullopt : std::optional(target{text, QString(), place});
}

std::optional<window_tips::target> window_tips::target_at(QWidget* widget, const QPoint& at) const {
    if (const auto* source = dynamic_cast<const sheet_source*>(widget)) {
        const auto found = source->sheet_at(at);
        return found ? std::optional(target{found->first, QString(), found->second}) : std::nullopt;
    }
    const QWidget* first = widget;
    if (const auto* header = qobject_cast<const QHeaderView*>(widget->parentWidget()); header != nullptr && header->viewport() == widget && header->model() != nullptr) {
        const int section = header->logicalIndexAt(at);
        const bool across = header->orientation() == Qt::Horizontal;
        const int start = header->sectionViewportPosition(section);
        const QRect place = across ? QRect(start, 0, header->sectionSize(section), widget->height()) : QRect(0, start, widget->width(), header->sectionSize(section));
        return section < 0 ? std::nullopt : target_of(std::nullopt, std::nullopt, std::nullopt, header->model()->headerData(section, header->orientation(), Qt::ToolTipRole).toString(), place);
    }
    if (const auto* view = qobject_cast<const QAbstractItemView*>(widget->parentWidget()); view != nullptr && view->viewport() == widget) {
        const QModelIndex index = view->indexAt(at);
        const QString note = index.data(Qt::ToolTipRole).toString();
        if (const auto found = target_of(gear_in(index.data(GEAR_ROLE)), damage_in(index.data(DAMAGE_ROLE)), songs_in(index.data(SONGS_ROLE)), note.isEmpty() ? view->toolTip() : note, index.isValid() ? view->visualRect(index) : empty_part(*view))) {
            return found;
        }
        first = view->parentWidget();
    }
    for (const QWidget* each = first; each != nullptr; each = each->isWindow() ? nullptr : each->parentWidget()) {
        if (const std::optional<shown_sheet> sheet = sheet_shown_by(each)) {
            return target{*sheet, QString(), widget->rect()};
        }
        // a button inside a row of gear says what it does, so the nearest one counts
        if (const auto found = target_of(gear_shown_by(each), damage_shown_by(each), songs_shown_by(each), each->toolTip(), widget->rect())) {
            return found;
        }
        if (gear_shown_by(each)) {
            return std::nullopt;
        }
    }
    return std::nullopt;
}

tip_window* window_tips::made_tip(const target& found, const QSize& room, QWidget* parent) const {
    if (const auto* damage = std::get_if<shown_damage>(&found.tells)) {
        return new damage_tip(*damage, game.get(), icons, parent);
    }
    if (const auto* songs = std::get_if<shown_songs>(&found.tells)) {
        return new song_tip(*songs, game.get(), icons, parent);
    }
    if (const auto* sheet = std::get_if<shown_sheet>(&found.tells)) {
        return new sheet_tip(*sheet, game, icons, parent);
    }
    if (const auto* thing = std::get_if<shown_thing>(&found.tells)) {
        static const user_data::owned_list nothing({}, {}, {}, {});
        return new thing_tip(game, icons, *thing, owned != nullptr ? owned->get() : nothing, found.note, room, parent);
    }
    return new plain_tip(std::get<QString>(found.tells), parent);
}

bool window_tips::show_tip(QWidget* widget, const QPoint& at, const QPoint& cursor) {
    if (held && tip != nullptr) {
        // the mouse only crosses this place
        return true;
    }
    const std::optional<target> found = target_at(widget, at);
    if (found && tip != nullptr && over == widget && shown == found->tells) {
        area = found->area;
        return true;
    }
    hide_tip();
    if (!found) {
        return false;
    }
    QToolTip::hideText();
    // the window may stand on two screens
    const QScreen* under_mouse = QGuiApplication::screenAt(cursor);
    const QRect screen = (under_mouse != nullptr ? under_mouse : widget->screen())->availableGeometry();
    tip = made_tip(*found, screen.size(), widget->window());
    tip->adjustSize();
    tip->move(tip_window::place(cursor, tip->size(), screen));
    connect(tip, &tip_window::pinned, this, &window_tips::keep_pinned);
    // a search draws its cards again under the mouse
    place_goes = connect(widget, &QObject::destroyed, this, &window_tips::leave_place);
    tip->show();
    over = widget;
    shown = found->tells;
    area = found->area;
    if (QGuiApplication::keyboardModifiers().testFlag(Qt::AltModifier)) {
        hold_tip();
    }
    return true;
}

void window_tips::hide_tip() {
    held = false;
    away = false;
    disconnect(place_goes);
    if (tip != nullptr) {
        tip->disconnect(this);
        tip->hide();
        tip->deleteLater();
        tip = nullptr;
    }
    over = nullptr;
    shown.reset();
}

void window_tips::hold_tip() {
    if (tip == nullptr || held || !tip->can_pin()) {
        return;
    }
    held = true;
    tip->hold(true);
}

void window_tips::let_go() {
    held = false;
    if (away) {
        hide_tip();
    }
    else if (tip != nullptr) {
        tip->hold(false);
    }
}

void window_tips::leave_place() {
    if (held) {
        away = true;
    }
    else {
        hide_tip();
    }
}

void window_tips::keep_pinned() {
    std::erase(pinned, nullptr);
    pinned.push_back(tip);
    // from now on it goes only with its window
    tip->disconnect(this);
    tip = nullptr;
    hide_tip();
}

void window_tips::close_pinned(const QWidget* parent) {
    for (const QPointer<tip_window>& each : std::exchange(pinned, {})) {
        if (each != nullptr && parent != nullptr && each->parentWidget() != parent) {
            pinned.push_back(each);
        }
        else if (each != nullptr) {
            each->hide();
            each->deleteLater();
        }
    }
}

bool window_tips::eventFilter(QObject* watched, QEvent* event) {
    switch (event->type()) {
        case QEvent::ToolTip: {
            auto* widget = qobject_cast<QWidget*>(watched);
            if (widget == nullptr || !is_ours(widget)) {
                break;
            }
            // a tip has none of its own
            const auto* help = static_cast<QHelpEvent*>(event);
            return is_tip(widget) || show_tip(widget, help->pos(), help->globalPos());
        }
        case QEvent::MouseMove:
        case QEvent::HoverMove: {
            // the key may have been let go over another program
            if (held && !static_cast<QInputEvent*>(event)->modifiers().testFlag(Qt::AltModifier)) {
                let_go();
            }
            const QPoint at = event->type() == QEvent::MouseMove ? static_cast<QMouseEvent*>(event)->position().toPoint() : static_cast<QHoverEvent*>(event)->position().toPoint();
            if (tip != nullptr && watched == over) {
                if (area.contains(at)) {
                    away = false;
                }
                else {
                    leave_place();
                }
            }
            break;
        }
        case QEvent::Leave:
            if (tip != nullptr && watched == over) {
                leave_place();
            }
            break;
        case QEvent::Hide:
            if (tip != nullptr && watched == over) {
                leave_place();
            }
            if (const auto* widget = qobject_cast<QWidget*>(watched); widget != nullptr && widget->isWindow() && !event->spontaneous()) {
                close_pinned(widget);
            }
            break;
        case QEvent::MouseButtonPress:
        case QEvent::Wheel:
            if (tip != nullptr && !is_tip(watched)) {
                hide_tip();
            }
            break;
        case QEvent::ShortcutOverride:
            // Alt alone would open the menus
            if (tip != nullptr && tip->can_pin() && static_cast<QKeyEvent*>(event)->key() == Qt::Key_Alt) {
                hold_tip();
                return true;
            }
            break;
        case QEvent::KeyRelease:
            if (held && static_cast<QKeyEvent*>(event)->key() == Qt::Key_Alt) {
                let_go();
                return true;
            }
            break;
        case QEvent::KeyPress:
            if (tip != nullptr && tip->can_pin() && static_cast<QKeyEvent*>(event)->key() == Qt::Key_Alt) {
                hold_tip();
                return true;
            }
            [[fallthrough]];
        case QEvent::WindowDeactivate:
            if (tip != nullptr) {
                hide_tip();
            }
            break;
        default: break;
    }
    return QObject::eventFilter(watched, event);
}
