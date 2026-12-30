#include "tip_window.h"

#include <algorithm>

#include <QApplication>
#include <QHBoxLayout>
#include <QMouseEvent>
#include <QStackedWidget>
#include <QVBoxLayout>
#include <QWindow>

#include "card_colours.h"
#include "floating_ground.h"
#include "key_cap.h"
#include "tinted_label.h"
#include "tip_button.h"

namespace {
    // between the cursor and the tip
    constexpr int GAP = 16;
}

tip_window::tip_window(const bool can_pin, QWidget* parent)
    : QFrame(parent, Qt::ToolTip | Qt::FramelessWindowHint | Qt::WindowTransparentForInput) {
    setAttribute(Qt::WA_TranslucentBackground);
    setAttribute(Qt::WA_ShowWithoutActivating);
    setAttribute(Qt::WA_TransparentForMouseEvents, !can_pin);
    auto* all = new QVBoxLayout(this);
    all->setContentsMargins(0, 0, 0, 0);
    all->setSpacing(0);
    all->setSizeConstraint(QLayout::SetFixedSize);
    body = new QVBoxLayout();
    body->setContentsMargins(PADDING, PADDING - 2, PADDING, PADDING - 2);
    body->setSpacing(4);
    all->addLayout(body);
    if (!can_pin) {
        return;
    }
    auto* top = new QHBoxLayout();
    top->setSpacing(6);
    head = new QHBoxLayout();
    head->setSpacing(6);
    top->addLayout(head, 1);
    top->addSpacing(12);
    corner = new QStackedWidget(this);
    corner->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    auto* key = new key_cap("Alt", corner);
    key->setObjectName("tip_key");
    pin_button = new tip_button(tip_button::mark::pin, corner);
    pin_button->setObjectName("tip_pin");
    pin_button->setAccessibleName(qtTrId("tip.pin"));
    connect(pin_button, &QAbstractButton::clicked, this, &tip_window::pin);
    corner->addWidget(key);
    corner->addWidget(pin_button);
    top->addWidget(corner, 0, Qt::AlignTop);
    close_button = new tip_button(tip_button::mark::close, this);
    close_button->setObjectName("tip_close");
    close_button->setAccessibleName(qtTrId("common.close"));
    close_button->hide();
    connect(close_button, &QAbstractButton::clicked, this, [this] {
        hide();
        deleteLater();
    });
    top->addWidget(close_button, 0, Qt::AlignTop);
    body->addLayout(top);
    foot = new QWidget(this);
    auto* foot_rows = new QVBoxLayout(foot);
    foot_rows->setContentsMargins(PADDING, 0, PADDING, PADDING - 2);
    foot_rows->setSpacing(4);
    foot_rows->addWidget(rule(foot));
    auto* hint = new tinted_label(qtTrId("tip.hold-alt"), muted_colour, foot);
    hint->setObjectName("tip_hint");
    foot_rows->addWidget(hint);
    all->addWidget(foot);
}

void tip_window::add_text_line(const QString& line) {
    lines.append(line);
}

QWidget* tip_window::rule(QWidget* parent) {
    auto* line = new QFrame(parent);
    line->setObjectName("tip_rule");
    line->setFixedHeight(1);
    line->setAutoFillBackground(true);
    QPalette colours = line->palette();
    colours.setColor(QPalette::Window, line_colour(QApplication::palette()));
    line->setPalette(colours);
    return line;
}

void tip_window::add_rule() {
    body->addWidget(rule(this));
}

QPoint tip_window::place(const QPoint& cursor, const QSize& size, const QRect& screen) {
    int x = cursor.x() + GAP;
    if (x + size.width() > screen.right() + 1) {
        x = cursor.x() - GAP - size.width();
    }
    // where neither side has the room the tip covers the cursor
    x = std::clamp(x, screen.left(), std::max(screen.left(), screen.right() + 1 - size.width()));
    return {x, std::clamp(cursor.y(), screen.top(), std::max(screen.top(), screen.bottom() + 1 - size.height()))};
}

void tip_window::hold(const bool held) {
    if (pinned_now || !can_pin()) {
        return;
    }
    corner->setCurrentIndex(held ? 1 : 0);
    // setWindowFlags would hide it
    overrideWindowFlags(windowFlags().setFlag(Qt::WindowTransparentForInput, !held));
    if (windowHandle() != nullptr) {
        windowHandle()->setFlag(Qt::WindowTransparentForInput, !held);
    }
}

void tip_window::pin() {
    if (pinned_now || !can_pin()) {
        return;
    }
    pinned_now = true;
    corner->hide();
    foot->hide();
    close_button->show();
    // a tool goes behind other programs together with its window, a tool tip stays over them
    const QPoint before = pos();
    const bool shown = isVisible();
    // the window stays active, or its places would open no tips
    setWindowFlags(Qt::Tool | Qt::FramelessWindowHint | Qt::WindowDoesNotAcceptFocus);
    move(before);
    setVisible(shown);
    setCursor(Qt::SizeAllCursor);
    close_button->setCursor(Qt::ArrowCursor);
    Q_EMIT pinned();
}

void tip_window::paintEvent(QPaintEvent*) {
    paint_floating_ground(*this);
}

void tip_window::mousePressEvent(QMouseEvent* event) {
    if (!pinned_now || event->button() != Qt::LeftButton) {
        return;
    }
    // Wayland lets only the desktop move a window
    if (QGuiApplication::platformName().startsWith("wayland")) {
        windowHandle()->startSystemMove();
        return;
    }
    held = event->globalPosition().toPoint() - pos();
}

void tip_window::mouseMoveEvent(QMouseEvent* event) {
    if (held) {
        move(event->globalPosition().toPoint() - *held);
    }
}

void tip_window::mouseReleaseEvent(QMouseEvent*) {
    held.reset();
}
