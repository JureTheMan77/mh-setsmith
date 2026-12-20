#include "history_buttons.h"

#include <QHBoxLayout>

#include "history_button.h"

history_buttons::history_buttons(QUndoStack* stack, QWidget* parent) : QWidget(parent) {
    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(4);
    auto* undo = new history_button(stack, history_direction::undo, this);
    undo->setObjectName("history_undo");
    auto* redo = new history_button(stack, history_direction::redo, this);
    redo->setObjectName("history_redo");
    layout->addWidget(undo);
    layout->addWidget(redo);
}
