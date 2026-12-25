//
// Shows the tip of the key materials wherever a widget of one window names gear or a material
//

#ifndef SETSMITH_KEY_TIPS_H
#define SETSMITH_KEY_TIPS_H

#include <memory>
#include <optional>

#include <QObject>
#include <QPointer>
#include <QRect>

#include "search_session/loaded_game.h"
#include "shown_gear.h"

class QHelpEvent;
class QWidget;
class game_icons;
class key_tip;
class owned_state;

// takes the tool tip events of the window and its dialogs, the ones over anything else go on
class key_tips : public QObject {
    Q_OBJECT

private:
    // what the mouse rests on
    struct target {
        shown_thing thing;
        QString note; // the plain tool tip of the place
        QRect area; // of the place, in the widget under the mouse
    };

    QWidget* window;
    std::shared_ptr<const user_data::loaded_game> game;
    std::shared_ptr<const game_icons> icons;
    QPointer<const owned_state> owned;
    QPointer<key_tip> tip;
    QPointer<QWidget> over;
    std::optional<shown_thing> shown;
    QRect area;

    // the window or one of its dialogs
    [[nodiscard]] bool is_ours(const QWidget* widget) const;
    [[nodiscard]] std::optional<target> target_at(QWidget* widget, const QPoint& at) const;
    [[nodiscard]] bool show_tip(QWidget* widget, const QHelpEvent& event);
    void hide_tip();

public:
    explicit key_tips(QWidget* window);

    void set_game(std::shared_ptr<const user_data::loaded_game> game, std::shared_ptr<const game_icons> icons);

    // the hunter whose materials are ticked, nothing for none
    void set_owned(const owned_state* owned);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
};

#endif //SETSMITH_KEY_TIPS_H
