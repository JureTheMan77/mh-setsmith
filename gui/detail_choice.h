//
// A choice inside a panel of the reference: it gets narrow with the panel, its list does not, and the wheel turns it only while it has focus
//

#ifndef SETSMITH_DETAIL_CHOICE_H
#define SETSMITH_DETAIL_CHOICE_H

#include "long_name_box.h"

class detail_choice : public long_name_box {
    Q_OBJECT

protected:
    void wheelEvent(QWheelEvent* event) override;

public:
    explicit detail_choice(QWidget* parent = nullptr);

    [[nodiscard]] QSize minimumSizeHint() const override;
};

#endif //SETSMITH_DETAIL_CHOICE_H
