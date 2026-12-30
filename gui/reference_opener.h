//
// Opens what a card or a list shows in Reference: Shift with a click at once, a right click through a menu
//

#ifndef SETSMITH_REFERENCE_OPENER_H
#define SETSMITH_REFERENCE_OPENER_H

#include <functional>
#include <optional>

#include <QObject>
#include <QPointer>

#include "shown_gear.h"

class QMouseEvent;
class QPoint;
class QWidget;

// before anything else the click would do; dialogs and tips are other windows and keep their clicks
class reference_opener : public QObject {
    Q_OBJECT

private:
    QWidget* window;
    const QWidget* page;
    std::function<bool(const shown_thing&)> knows;
    // between the press and the release
    QPointer<const QWidget> pressed;
    std::optional<shown_thing> chosen;
    // the second click of a double one lands on the page that just opened
    bool opened = false;
    // its release goes the same way
    bool doubled = false;

    // nothing over the page, and for what cannot be opened
    [[nodiscard]] std::optional<shown_thing> thing_at(const QWidget* widget, const QPoint& at) const;
    [[nodiscard]] bool take_press(const QWidget* widget, const QMouseEvent& event);
    [[nodiscard]] bool take_release(const QWidget* widget, const QMouseEvent& event);
    void offer(const shown_thing& thing, const QPoint& cursor);

public:
    // the names of the page are links already; knows tells what can be opened
    reference_opener(QWidget* window, const QWidget* page, std::function<bool(const shown_thing&)> knows);

Q_SIGNALS:
    void requested(const shown_thing& thing);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
};

#endif //SETSMITH_REFERENCE_OPENER_H
