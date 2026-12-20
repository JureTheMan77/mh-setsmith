//
// A combo box that turns with the wheel only while it has focus, so that the wheel scrolls the diagram over it
//

#ifndef SETSMITH_COUNT_BOX_H
#define SETSMITH_COUNT_BOX_H

#include <QComboBox>

class count_box : public QComboBox {
    Q_OBJECT

protected:
    void wheelEvent(QWheelEvent* event) override;

public:
    explicit count_box(QWidget* parent = nullptr);
};

#endif //SETSMITH_COUNT_BOX_H
