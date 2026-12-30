//
// A combo box that gets narrow when there is no room, but opens a list as wide as its longest name.
//

#ifndef SETSMITH_LONG_NAME_BOX_H
#define SETSMITH_LONG_NAME_BOX_H

#include <QComboBox>

class long_name_box : public QComboBox {
    Q_OBJECT

public:
    using QComboBox::QComboBox;

    void showPopup() override;
};

#endif //SETSMITH_LONG_NAME_BOX_H
