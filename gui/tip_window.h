//
// The window of every tooltip: the ground, the place beside the cursor, the pin, which shows while the tip is held, and moving it when pinned
//

#ifndef SETSMITH_TIP_WINDOW_H
#define SETSMITH_TIP_WINDOW_H

#include <optional>

#include <QFrame>
#include <QPoint>
#include <QString>
#include <QStringList>

class QHBoxLayout;
class QStackedWidget;
class QVBoxLayout;
class tip_button;

class tip_window : public QFrame {
    Q_OBJECT

private:
    tip_button* pin_button = nullptr;
    tip_button* close_button = nullptr;
    // the key that holds the tip, or the pin
    QStackedWidget* corner = nullptr;
    QHBoxLayout* head = nullptr;
    QVBoxLayout* body = nullptr;
    // below everything, tells how to keep the tip
    QWidget* foot = nullptr;
    QStringList lines;
    bool pinned_now = false;
    // from the corner of the window to the mouse that drags it
    std::optional<QPoint> held;

protected:
    static constexpr int PADDING = 10;

    // a plain one has no head
    tip_window(bool can_pin, QWidget* parent);

    // the row that ends with the pin
    [[nodiscard]] QHBoxLayout* head_row() const {
        return head;
    }

    [[nodiscard]] QVBoxLayout* rows() const {
        return body;
    }

    void add_text_line(const QString& line);
    void add_rule();

    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;

public:
    // a line between the parts of a tip
    [[nodiscard]] static QWidget* rule(QWidget* parent);

    // right of the cursor, left of it without the room, moved so that the whole tip is on the screen
    [[nodiscard]] static QPoint place(const QPoint& cursor, const QSize& size, const QRect& screen);

    // the mouse goes through a tip that is not held
    void hold(bool held);

    // stays until it is closed, moves with the mouse
    void pin();

    [[nodiscard]] bool is_pinned() const {
        return pinned_now;
    }

    [[nodiscard]] bool can_pin() const {
        return pin_button != nullptr;
    }

    // what the tip says, line by line
    [[nodiscard]] QStringList text_lines() const {
        return lines;
    }

Q_SIGNALS:
    void pinned();
};

#endif //SETSMITH_TIP_WINDOW_H
