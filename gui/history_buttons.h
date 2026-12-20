//
// Undo and Redo of one history side by side.
//

#ifndef SETSMITH_HISTORY_BUTTONS_H
#define SETSMITH_HISTORY_BUTTONS_H

#include <QWidget>

class QUndoStack;

class history_buttons : public QWidget {
    Q_OBJECT

public:
    explicit history_buttons(QUndoStack* stack, QWidget* parent = nullptr);
};

#endif //SETSMITH_HISTORY_BUTTONS_H
