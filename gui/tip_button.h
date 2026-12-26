//
// The pin and the cross in the corner of a tooltip, drawn here because not every desktop has the icons
//

#ifndef SETSMITH_TIP_BUTTON_H
#define SETSMITH_TIP_BUTTON_H

#include <QAbstractButton>

class tip_button : public QAbstractButton {
    Q_OBJECT

public:
    enum class mark { pin, close };

private:
    mark kind;

protected:
    void paintEvent(QPaintEvent* event) override;

public:
    tip_button(mark kind, QWidget* parent);

    [[nodiscard]] QSize sizeHint() const override;
};

#endif //SETSMITH_TIP_BUTTON_H
