//
// A spin box that turns with the wheel only while it has focus, so that the wheel scrolls the list it stands in
//

#ifndef SETSMITH_AMOUNT_BOX_H
#define SETSMITH_AMOUNT_BOX_H

#include <QSpinBox>

class amount_box : public QSpinBox {
    Q_OBJECT

protected:
    void wheelEvent(QWheelEvent* event) override;

public:
    explicit amount_box(QWidget* parent = nullptr);
};

#endif //SETSMITH_AMOUNT_BOX_H
