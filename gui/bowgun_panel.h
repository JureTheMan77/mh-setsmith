#ifndef SETSMITH_BOWGUN_PANEL_H
#define SETSMITH_BOWGUN_PANEL_H

#include <QFrame>

// the framed editor of a bowgun beside its row: a click or a turn of the wheel beside it, or a focus elsewhere, leaves it
class bowgun_panel : public QFrame {
    Q_OBJECT

private:
    bool gone = false;

    void leave();

protected:
    // of the whole program: not every widget takes the focus when it is clicked
    bool eventFilter(QObject* watched, QEvent* event) override;
    void paintEvent(QPaintEvent* event) override;
    // the ground of the panel takes them, the list under it would scroll or change its row
    void mousePressEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;

public:
    explicit bowgun_panel(QWidget* parent);

    // over the area it lies on: under the row, above it when there is no room under it
    void place_beside(const QRect& row);

Q_SIGNALS:
    // once, the panel then waits for its delegate to close it
    void left();
};

#endif //SETSMITH_BOWGUN_PANEL_H
