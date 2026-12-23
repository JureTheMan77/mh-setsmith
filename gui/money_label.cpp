#include "money_label.h"

#include <algorithm>
#include <memory>

#include <QFontMetrics>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPen>
#include <QSpinBox>

#include "cost_text.h"
#include "save_game/hunter_block.h"

money_label::money_label(QWidget* parent) : QLabel(parent) {
    setTextFormat(Qt::PlainText);
    setFocusPolicy(Qt::StrongFocus);
    setCursor(Qt::PointingHandCursor);
    setToolTip("Change the money");
    setAccessibleName("Money");
    QFont large = font();
    large.setBold(true);
    if (large.pointSizeF() > 0) {
        large.setPointSizeF(large.pointSizeF() * 1.5);
    }
    else {
        large.setPixelSize(large.pixelSize() * 3 / 2);
    }
    setFont(large);
    set_money(std::nullopt);
    // the box over the amount covers no neighbour
    const std::unique_ptr<QSpinBox> probe(new_box(this));
    setMinimumWidth(probe->width());
}

void money_label::set_money(const std::optional<int> new_money) {
    money = new_money;
    setText(money.has_value() ? money_text(static_cast<std::uint64_t>(*money)) : QStringLiteral("—"));
}

QSpinBox* money_label::new_box(QWidget* parent) const {
    auto* made = new QSpinBox(parent);
    made->setObjectName("money_box");
    made->setAccessibleName("Money");
    made->setFont(font());
    made->setRange(0, save_game::HIGHEST_MONEY);
    made->setGroupSeparatorShown(true);
    made->setSuffix("z");
    made->setValue(money.value_or(0));
    made->adjustSize();
    return made;
}

void money_label::edit() {
    if (box != nullptr) {
        return;
    }
    QWidget* host = parentWidget() != nullptr ? parentWidget() : this;
    box = new_box(host);
    box->move(mapTo(host, QPoint(0, (height() - box->height()) / 2)));
    box->installEventFilter(this);
    connect(box, &QSpinBox::editingFinished, this, [this] { finish(true); });
    box->show();
    box->raise();
    box->setFocus();
    box->selectAll();
}

void money_label::finish(const bool keep) {
    if (box == nullptr) {
        return;
    }
    // the box loses the focus as it goes, which would finish it again
    QSpinBox* closed = box;
    box = nullptr;
    closed->removeEventFilter(this);
    const int amount = closed->value();
    // Enter and Escape leave the focus in the box, else something else has it and keeps it
    const bool by_key = closed->hasFocus();
    closed->hide();
    closed->deleteLater();
    if (by_key) {
        setFocus();
    }
    // a box over unknown money shows 0, only Enter makes that the money
    if (keep && amount != money.value_or(by_key ? -1 : 0)) {
        Q_EMIT money_changed(amount);
    }
}

void money_label::paintEvent(QPaintEvent* event) {
    QLabel::paintEvent(event);
    const QFontMetrics metrics = fontMetrics();
    const QRect inside = contentsRect();
    const int end = inside.left() + metrics.horizontalAdvance(text());
    const int y = inside.top() + (inside.height() - metrics.height()) / 2 + metrics.ascent() + std::max(1, metrics.underlinePos());
    QPainter painter(this);
    painter.setPen(QPen(palette().color(foregroundRole()), 1, Qt::DotLine));
    painter.drawLine(inside.left(), y, end - 1, y);
}

void money_label::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) {
        edit();
        event->accept();
        return;
    }
    QLabel::mousePressEvent(event);
}

void money_label::mouseReleaseEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) {
        event->accept();
        return;
    }
    QLabel::mouseReleaseEvent(event);
}

void money_label::keyPressEvent(QKeyEvent* event) {
    if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter || event->key() == Qt::Key_Space) {
        edit();
        event->accept();
        return;
    }
    QLabel::keyPressEvent(event);
}

bool money_label::eventFilter(QObject* watched, QEvent* event) {
    if (watched == box && event->type() == QEvent::KeyPress && dynamic_cast<QKeyEvent*>(event)->key() == Qt::Key_Escape) {
        finish(false);
        return true;
    }
    return QLabel::eventFilter(watched, event);
}
