#include "pinned_head.h"

#include <QAbstractItemDelegate>
#include <QCoreApplication>
#include <QHelpEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QStyleOptionViewItem>

#include "link_table.h"

pinned_head::pinned_head(link_table* table) : QWidget(table->viewport()), table(table) {
    setObjectName("pinned_head");
    setMouseTracking(true);
    hide();
}

void pinned_head::place(const int head_row, const int top) {
    row = head_row;
    const int over = table->rowViewportPosition(row);
    const int height = table->rowHeight(row);
    const bool is_needed = top > over && top + 2 * height < table->viewport()->height();
    if (is_needed) {
        setGeometry(0, top, table->viewport()->width(), height);
        raise();
        update();
    }
    setVisible(is_needed);
}

bool pinned_head::event(QEvent* event) {
    const QPoint over(0, table->rowViewportPosition(row));
    switch (event->type()) {
        case QEvent::MouseMove:
        case QEvent::MouseButtonPress:
        case QEvent::MouseButtonRelease: {
            const auto* mouse = static_cast<QMouseEvent*>(event);
            QMouseEvent there(mouse->type(), mouse->position() + over, mouse->globalPosition(), mouse->button(), mouse->buttons(), mouse->modifiers());
            QCoreApplication::sendEvent(table->viewport(), &there);
            update();
            return true;
        }
        case QEvent::ToolTip: {
            const auto* help = static_cast<QHelpEvent*>(event);
            QHelpEvent there(help->type(), help->pos() + over, help->globalPos());
            return QCoreApplication::sendEvent(table->viewport(), &there);
        }
        case QEvent::Leave: {
            QEvent there(QEvent::Leave);
            QCoreApplication::sendEvent(table->viewport(), &there);
            update();
            break;
        }
        default: break;
    }
    return QWidget::event(event);
}

void pinned_head::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    // the rows go under it
    const QWidget* ground = table->panel();
    painter.fillRect(rect(), ground->palette().color(ground->backgroundRole()));
    for (int column = 0; column < table->model()->columnCount(); column++) {
        QStyleOptionViewItem option;
        option.initFrom(table);
        option.rect = QRect(table->columnViewportPosition(column), 0, table->columnWidth(column), height());
        table->itemDelegate()->paint(&painter, option, table->model()->index(row, column));
    }
}
