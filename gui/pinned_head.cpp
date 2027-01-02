#include "pinned_head.h"

#include <algorithm>

#include <QAbstractItemDelegate>
#include <QCoreApplication>
#include <QHeaderView>
#include <QHelpEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QStyleOptionViewItem>

#include "link_table.h"
#include "link_table_delegate.h"

pinned_head::pinned_head(link_table* table) : QWidget(table->viewport()), table(table) {
    setObjectName("pinned_head");
    setMouseTracking(true);
    hide();
}

int pinned_head::text_top(const int heading_row) const {
    return table->rowViewportPosition(heading_row) + table->rowHeight(heading_row) - table->verticalHeader()->defaultSectionSize();
}

void pinned_head::find_heading(const int under) {
    heading.reset();
    pushed = 0;
    for (int next = row + 1; next < table->model()->rowCount(); next++) {
        if (!table->get_rows().is_heading(next)) {
            continue;
        }
        if (text_top(next) > under) {
            pushed = heading ? std::max(0, under + table->verticalHeader()->defaultSectionSize() - text_top(next)) : 0;
            return;
        }
        heading = next;
    }
}

void pinned_head::place(const int head_row, const int top) {
    row = head_row;
    const int of_head = table->rowHeight(row);
    find_heading(top + of_head);
    const int height = of_head + (heading ? table->verticalHeader()->defaultSectionSize() - pushed : 0);
    const bool is_needed = top > table->rowViewportPosition(row) && top + height + of_head < table->viewport()->height();
    if (is_needed) {
        setGeometry(0, top, table->viewport()->width(), height);
        raise();
        update();
    }
    setVisible(is_needed);
}

QString pinned_head::told_group() const {
    return heading ? table->model()->index(*heading, 0).data().toString() : QString();
}

bool pinned_head::event(QEvent* event) {
    // the first heading is right under the head, over that the mouse does nothing either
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
    const QColor colour = ground->palette().color(ground->backgroundRole());
    painter.fillRect(rect(), colour);
    QStyleOptionViewItem option;
    option.initFrom(table);
    const int of_head = table->rowHeight(row);
    if (heading) {
        option.rect = QRect(0, height() - table->rowHeight(*heading), width(), table->rowHeight(*heading));
        table->itemDelegate()->paint(&painter, option, table->model()->index(*heading, 0));
        // the rows are cut there
        const int last = table->horizontalHeader()->logicalIndex(table->model()->columnCount() - 1);
        const int end = table->columnViewportPosition(last) + table->columnWidth(last) - table->get_gap();
        link_table_delegate::draw_line(&painter, QRect(0, height() - 1, end, 1), link_table_model::row_line::faint_above);
        painter.fillRect(QRect(0, 0, width(), of_head), colour);
    }
    for (int column = 0; column < table->model()->columnCount(); column++) {
        option.rect = QRect(table->columnViewportPosition(column), 0, table->columnWidth(column), of_head);
        table->itemDelegate()->paint(&painter, option, table->model()->index(row, column));
    }
}
