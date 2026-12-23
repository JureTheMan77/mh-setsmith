#include "edit_label.h"

#include <algorithm>
#include <memory>

#include <QApplication>
#include <QFontMetrics>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPen>
#include <QSpinBox>

edit_label::edit_label(const QString& text, QWidget* parent) : QLabel(text, parent) {
    setTextFormat(Qt::PlainText);
    setFocusPolicy(Qt::StrongFocus);
    setCursor(Qt::PointingHandCursor);
}

void edit_label::keep_room_for_box() {
    const std::unique_ptr<QSpinBox> probe(new_box(this));
    setMinimumWidth(probe->width());
}

void edit_label::edit() {
    if (box != nullptr) {
        return;
    }
    // over the nearest widget with room for it, the label itself is often narrower
    QWidget* host = parentWidget() != nullptr ? parentWidget() : this;
    box = new_box(host);
    while (host->parentWidget() != nullptr && !host->isWindow() && !host->rect().contains(QRect(mapTo(host, QPoint()), box->size()))) {
        host = host->parentWidget();
    }
    box->setParent(host);
    box->move(mapTo(host, QPoint(0, (height() - box->height()) / 2)));
    // Enter leaves the focus in the box, else something else took it
    connect(box, &QSpinBox::editingFinished, this, [this] { finish(true, box != nullptr && box->hasFocus()); });
    box->show();
    box->raise();
    box->setFocus();
    box->selectAll();
    // a click on the label would take the focus before the filter sees it, close the box and open it again
    setFocusPolicy(Qt::TabFocus);
    qApp->installEventFilter(this);
}

void edit_label::finish(const bool keep, const bool by_key) {
    if (box == nullptr) {
        return;
    }
    qApp->removeEventFilter(this);
    setFocusPolicy(Qt::StrongFocus);
    // the box loses the focus as it goes, which would finish it again
    QSpinBox* closed = box;
    box = nullptr;
    const int typed = closed->value();
    const bool focused = closed->hasFocus();
    closed->hide();
    closed->deleteLater();
    if (focused) {
        setFocus();
    }
    if (keep) {
        take(typed, by_key);
    }
}

void edit_label::paintEvent(QPaintEvent* event) {
    QLabel::paintEvent(event);
    // the text is plain, on the left and in the middle of the height
    const QFontMetrics metrics = fontMetrics();
    const QRect inside = contentsRect();
    const int start = inside.left() + metrics.horizontalAdvance(before_number());
    const int end = start + metrics.horizontalAdvance(number());
    const int y = inside.top() + (inside.height() - metrics.height()) / 2 + metrics.ascent() + std::max(1, metrics.underlinePos());
    QPainter painter(this);
    painter.setPen(QPen(palette().color(foregroundRole()), 1, Qt::DotLine));
    painter.drawLine(start, y, end - 1, y);
}

void edit_label::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) {
        edit();
        event->accept();
        return;
    }
    QLabel::mousePressEvent(event);
}

void edit_label::mouseReleaseEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) {
        event->accept();
        return;
    }
    QLabel::mouseReleaseEvent(event);
}

void edit_label::keyPressEvent(QKeyEvent* event) {
    if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter || event->key() == Qt::Key_Space) {
        edit();
        event->accept();
        return;
    }
    QLabel::keyPressEvent(event);
}

bool edit_label::eventFilter(QObject* watched, QEvent* event) {
    if (box == nullptr) {
        return QLabel::eventFilter(watched, event);
    }
    if (watched == box && event->type() == QEvent::KeyPress && dynamic_cast<QKeyEvent*>(event)->key() == Qt::Key_Escape) {
        finish(false, true);
        return true;
    }
    if (event->type() == QEvent::MouseButtonPress && QApplication::activePopupWidget() == nullptr) {
        const auto* pressed = qobject_cast<QWidget*>(watched);
        if (pressed != nullptr && pressed != box && !box->isAncestorOf(pressed)) {
            // a click on the label beside its box only closes it
            const bool own = pressed == this;
            finish(true, false);
            return own;
        }
    }
    return QLabel::eventFilter(watched, event);
}
