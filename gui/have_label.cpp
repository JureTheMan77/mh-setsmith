#include "have_label.h"

#include <algorithm>
#include <memory>
#include <utility>

#include <QFontMetrics>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPen>
#include <QSpinBox>
#include <QStyle>
#include <QStyleOptionSpinBox>

#include "owned_item.h"

using namespace Qt::Literals::StringLiterals;

have_label::have_label(const QString& text, QString prefix, const int have, const int need, const int lowest, QWidget* parent)
    : QLabel(text, parent), prefix(std::move(prefix)), have(have), need(need), lowest(lowest) {
    setTextFormat(Qt::PlainText);
    setFocusPolicy(Qt::StrongFocus);
    setCursor(Qt::PointingHandCursor);
    setToolTip("Change how many you have");
    // the box over the count covers no neighbour, however wide the style draws it
    setMinimumWidth(box_width());
}

QSpinBox* have_label::new_box(QWidget* parent) const {
    auto* made = new QSpinBox(parent);
    made->setObjectName("have_box");
    made->setAccessibleName(text());
    made->setRange(lowest, HIGHEST_COUNT);
    made->setValue(have);
    made->setPrefix(prefix);
    made->setSuffix(u"/%1"_s.arg(need));
    made->adjustSize();
    // the size for the highest count would cover the next item, so the text of now with a digit of room
    QStyleOptionSpinBox option;
    option.initFrom(made);
    option.rect = made->rect();
    option.subControls = QStyle::SC_All;
    option.buttonSymbols = made->buttonSymbols();
    option.frame = made->hasFrame();
    const QRect field = made->style()->subControlRect(QStyle::CC_SpinBox, &option, QStyle::SC_SpinBoxEditField, made);
    made->resize(std::min(made->width(), made->width() - field.width() + made->fontMetrics().horizontalAdvance(made->text() + "0")), made->height());
    return made;
}

int have_label::box_width() {
    const std::unique_ptr<QSpinBox> probe(new_box(this));
    return probe->width();
}

void have_label::edit() {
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
    box->installEventFilter(this);
    connect(box, &QSpinBox::editingFinished, this, [this] { finish(true); });
    box->show();
    box->raise();
    box->setFocus();
    box->selectAll();
}

void have_label::finish(const bool keep) {
    if (box == nullptr) {
        return;
    }
    // the box loses the focus as it goes, which would finish it again
    QSpinBox* closed = box;
    box = nullptr;
    closed->removeEventFilter(this);
    const int count = closed->value();
    closed->hide();
    closed->deleteLater();
    if (keep && count != have) {
        Q_EMIT have_changed(count);
    }
    else {
        setFocus();
    }
}

void have_label::paintEvent(QPaintEvent* event) {
    QLabel::paintEvent(event);
    // the text is plain, on the left and in the middle of the height
    const QFontMetrics metrics = fontMetrics();
    const QRect inside = contentsRect();
    const int start = inside.left() + metrics.horizontalAdvance(prefix);
    const int end = start + metrics.horizontalAdvance(QString::number(have));
    const int y = inside.top() + (inside.height() - metrics.height()) / 2 + metrics.ascent() + std::max(1, metrics.underlinePos());
    QPainter painter(this);
    painter.setPen(QPen(palette().color(foregroundRole()), 1, Qt::DotLine));
    painter.drawLine(start, y, end - 1, y);
}

void have_label::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) {
        edit();
        event->accept();
        return;
    }
    QLabel::mousePressEvent(event);
}

void have_label::mouseReleaseEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) {
        event->accept();
        return;
    }
    QLabel::mouseReleaseEvent(event);
}

void have_label::keyPressEvent(QKeyEvent* event) {
    if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter || event->key() == Qt::Key_Space) {
        edit();
        event->accept();
        return;
    }
    QLabel::keyPressEvent(event);
}

bool have_label::eventFilter(QObject* watched, QEvent* event) {
    if (watched == box && event->type() == QEvent::KeyPress && dynamic_cast<QKeyEvent*>(event)->key() == Qt::Key_Escape) {
        finish(false);
        return true;
    }
    return QLabel::eventFilter(watched, event);
}
