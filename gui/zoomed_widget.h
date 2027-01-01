//
// What the map of a zone and the chain of a monster share: two buttons for the zoom, the wheel, a corner that stretches the frame, and a picture that is pulled around when it is larger than its frame
//

#ifndef SETSMITH_ZOOMED_WIDGET_H
#define SETSMITH_ZOOMED_WIDGET_H

#include <optional>

#include <QPointF>
#include <QSize>
#include <QSizeF>
#include <QWidget>

class QToolButton;

class zoomed_widget : public QWidget {
    Q_OBJECT

private:
    QToolButton* farther;
    QToolButton* nearer;
    QWidget* grip;
    std::optional<QSize> chosen_frame;
    int room = 0; // of the page, 0 before the first fit
    QPointF offset; // of what is shown
    std::optional<QPointF> pressed;
    QPointF offset_at_press;
    bool dragged = false;
    int turned = 0; // of the wheel, a touchpad sends small parts of a step

    void place_buttons();

protected:
    explicit zoomed_widget(QWidget* parent);

    [[nodiscard]] const QPointF& get_offset() const {
        return offset;
    }

    // by the user
    [[nodiscard]] const std::optional<QSize>& get_chosen_frame() const {
        return chosen_frame;
    }

    [[nodiscard]] int get_room() const {
        return room;
    }

    // it is as large as the frame asks, what is in the middle stays there
    virtual void take_frame() = 0;

    // as large as it is drawn, the widget is the part that is seen
    [[nodiscard]] virtual QSizeF full_size() const = 0;
    void move_to(const QPointF& new_offset);
    // after every change of the zoom or the room
    void renew_buttons();

    // where a click does something
    [[nodiscard]] virtual bool is_link(const QPointF& at) const;
    virtual void click_at(const QPointF& at);

    void mouseMoveEvent(QMouseEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    // with Ctrl, without it the panel scrolls
    void wheelEvent(QWheelEvent* event) override;

public:
    static constexpr int MOST_ROOM = 640; // on every page until the user pulls it larger
    static constexpr int MOST_HEIGHT = 1280;
    static constexpr QSize LEAST_FRAME{160, 120};
    static constexpr int GRIP = 16;
    static constexpr int BUTTON = 24;
    static constexpr int BUTTON_GAP = 4; // around each

    [[nodiscard]] virtual bool can_step(bool nearer) const = 0;

    // a whole step nearer or farther, what is under the point stays there
    virtual void step_zoom(bool nearer, const QPointF& kept) = 0;

    // whether it is larger than its room
    [[nodiscard]] bool is_pulled() const;

    // both buttons, in the corner on the right
    [[nodiscard]] QRect buttons_place() const;

    // the page has so much room for it
    void fit(int new_room);

    // as it was left on another page, nothing for as large as it fits
    void set_frame(const std::optional<QSize>& frame);

    // the user does
    void stretch(const std::optional<QSize>& wanted);

Q_SIGNALS:
    void frame_chosen(const std::optional<QSize>& frame);
};

#endif //SETSMITH_ZOOMED_WIDGET_H
