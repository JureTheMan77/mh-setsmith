//
// A tooltip of text alone, in the look of the others
//

#ifndef SETSMITH_PLAIN_TIP_H
#define SETSMITH_PLAIN_TIP_H

#include "tip_window.h"

class plain_tip : public tip_window {
    Q_OBJECT

public:
    plain_tip(const QString& text, QWidget* parent);
};

#endif //SETSMITH_PLAIN_TIP_H
