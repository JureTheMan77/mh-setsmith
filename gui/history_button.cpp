#include "history_button.h"

#include <algorithm>

#include <QIcon>
#include <QApplication>
#include <QListWidget>
#include <QMenu>
#include <QUndoStack>
#include <QWidgetAction>

namespace {
    // the list grows with its steps up to this many rows, then it scrolls
    constexpr int VISIBLE_ROWS = 15;
    // a longer step is cut short on the button, the tip has all of it
    constexpr int STEP_CHARS = 28;
}

history_button::history_button(QUndoStack* stack, const history_direction direction, QWidget* parent)
    : QToolButton(parent), stack(stack), direction(direction) {
    setPopupMode(QToolButton::MenuButtonPopup);
    setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    setIcon(QIcon::fromTheme(direction == history_direction::undo ? "edit-undo" : "edit-redo"));
    auto* steps = new QMenu(this);
    list = new QListWidget(steps);
    list->setObjectName("history_list");
    list->setMouseTracking(true);
    list->setFrameShape(QFrame::StyledPanel);
    list->setSelectionMode(QAbstractItemView::MultiSelection);
    list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto* action = new QWidgetAction(steps);
    action->setDefaultWidget(list);
    steps->addAction(action);
    setMenu(steps);
    connect(steps, &QMenu::aboutToShow, this, &history_button::fill_list);
    // the rows from the top to the pointer are the steps a click takes
    connect(list, &QListWidget::itemEntered, this, [this](const QListWidgetItem* item) {
        const int last = list->row(item);
        for (int row = 0; row < list->count(); row++) {
            list->item(row)->setSelected(row <= last);
        }
    });
    connect(list, &QListWidget::itemClicked, this, [this, steps](const QListWidgetItem* item) {
        const int count = list->row(item) + 1;
        steps->hide();
        take(count);
    });
    connect(this, &QToolButton::clicked, this, [this] { take(1); });
    connect(stack, &QUndoStack::indexChanged, this, &history_button::show_step);
    connect(stack, &QUndoStack::undoTextChanged, this, &history_button::show_step);
    connect(stack, &QUndoStack::redoTextChanged, this, &history_button::show_step);
    show_step();
}

void history_button::show_step() {
    const bool undo = direction == history_direction::undo;
    const bool can = undo ? stack->canUndo() : stack->canRedo();
    const QString step = undo ? stack->undoText() : stack->redoText();
    const QString name = undo ? qtTrId("common.undo") : qtTrId("common.redo");
    if (!can || step.isEmpty()) {
        setText(name);
        setToolTip(QString());
    }
    else {
        const QString shown = fontMetrics().elidedText(step, Qt::ElideRight, fontMetrics().averageCharWidth() * STEP_CHARS);
        setText(name + " " + shown);
        setToolTip(shown == step ? QString() : name + " " + step);
    }
    setEnabled(can);
}

void history_button::fill_list() {
    // a name typed and not confirmed becomes its step now, not after the list shows
    if (QWidget* focused = QApplication::focusWidget(); focused != nullptr) {
        focused->clearFocus();
    }
    list->clear();
    if (direction == history_direction::undo) {
        for (int index = stack->index() - 1; index >= 0; index--) {
            list->addItem(stack->text(index));
        }
    }
    else {
        for (int index = stack->index(); index < stack->count(); index++) {
            list->addItem(stack->text(index));
        }
    }
    const int rows = std::min(list->count(), VISIBLE_ROWS);
    list->setFixedHeight(rows * std::max(list->sizeHintForRow(0), 1) + 2 * list->frameWidth());
    list->setFixedWidth(std::max(list->sizeHintForColumn(0) + 2 * list->frameWidth() + 16, width()));
}

void history_button::take(const int count) {
    stack->setIndex(direction == history_direction::undo ? stack->index() - count : stack->index() + count);
}
