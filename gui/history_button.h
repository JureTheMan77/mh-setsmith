//
// Undo or Redo with the next step in its text and an arrow beside it that lists the steps; a row of the list takes every step up to it.
//

#ifndef SETSMITH_HISTORY_BUTTON_H
#define SETSMITH_HISTORY_BUTTON_H

#include <QToolButton>

#include "history_direction.h"

class QListWidget;
class QUndoStack;

class history_button : public QToolButton {
    Q_OBJECT

private:
    QUndoStack* stack;
    history_direction direction;
    QListWidget* list = nullptr;

    void show_step();
    void fill_list();
    // count steps in the button's direction
    void take(int count);

public:
    history_button(QUndoStack* stack, history_direction direction, QWidget* parent = nullptr);
};

#endif //SETSMITH_HISTORY_BUTTON_H
