//
// Opens and closes the tooltips of one window and its dialogs
//

#ifndef SETSMITH_WINDOW_TIPS_H
#define SETSMITH_WINDOW_TIPS_H

#include <memory>
#include <optional>
#include <variant>
#include <vector>

#include <QObject>
#include <QPoint>
#include <QPointer>
#include <QRect>
#include <QString>
#include <QTimer>

#include "search_session/loaded_game.h"
#include "shown_gear.h"

class QWidget;
class game_icons;
class owned_state;
class tip_window;

// takes the tool tip events of the window and its dialogs, the ones over anything else go on
class window_tips : public QObject {
    Q_OBJECT

private:
    // text alone, the plain tooltip
    using subject = std::variant<QString, shown_thing, shown_damage, shown_songs>;

    // what the mouse rests on
    struct target {
        subject tells;
        QString note; // the plain tooltip of a place that shows gear
        QRect area; // of the place, in the widget under the mouse
    };

    // a place the mouse rested on while the tip before it waited
    struct waiting_place {
        QPointer<QWidget> widget;
        QPoint at;
        QPoint cursor;
    };

    QWidget* window;
    std::shared_ptr<const user_data::loaded_game> game;
    std::shared_ptr<const game_icons> icons;
    QPointer<const owned_state> owned;
    QPointer<tip_window> tip;
    QPointer<QWidget> over;
    std::optional<subject> shown;
    QRect area;
    // the time the mouse has to reach the tip
    QTimer leaving;
    bool on_tip = false;
    std::optional<waiting_place> waiting;
    std::vector<QPointer<tip_window>> pinned;
    // the end of the place
    QMetaObject::Connection place_goes;

    // the window or one of its dialogs
    [[nodiscard]] bool is_ours(const QWidget* widget) const;
    // a tip, pinned or not, or a part of it
    [[nodiscard]] static bool is_tip(const QObject* watched);
    [[nodiscard]] std::optional<target> target_of(const std::optional<shown_thing>& thing, const std::optional<shown_damage>& damage, const std::optional<shown_songs>& songs, const QString& text,
                                                  const QRect& area) const;
    [[nodiscard]] std::optional<target> target_at(QWidget* widget, const QPoint& at) const;
    [[nodiscard]] tip_window* made_tip(const target& found, const QSize& room, QWidget* parent) const;
    [[nodiscard]] bool show_tip(QWidget* widget, const QPoint& at, const QPoint& cursor);
    void hide_tip();
    // the mouse left the place, a tip that can be pinned waits for it
    void leave_place();
    void end_wait();
    void keep_pinned();
    void close_pinned(const QWidget* parent);

public:
    explicit window_tips(QWidget* window);

    // closes every tip, the pinned ones too
    void set_game(std::shared_ptr<const user_data::loaded_game> game, std::shared_ptr<const game_icons> icons);

    // the hunter whose materials are ticked, nothing for none
    void set_owned(const owned_state* owned);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
};

#endif //SETSMITH_WINDOW_TIPS_H
