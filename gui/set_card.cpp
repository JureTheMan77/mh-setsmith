#include "set_card.h"

#include <QApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QVBoxLayout>

#include "card_colours.h"
#include "card_parts.h"
#include "set_body.h"

namespace {
    // the colours of muted, good, link, bad and warn come from the palette, the card tints from card_colours
    const QString STYLE = R"(
QFrame#set_card { border: 1px solid rgba(128, 128, 128, 0.45); border-radius: 10px; background: rgba(128, 128, 128, %6); }
QFrame#set_card:hover { border-color: palette(highlight); background: rgba(128, 128, 128, %7); }
QLabel[chip="wanted"] { border: 1px solid %2; background: rgba(46, 160, 90, 0.22); border-radius: 9px; padding: 1px 8px; font-weight: bold; }
QLabel[chip="extra"] { border: 1px solid rgba(128, 128, 128, 0.6); background: rgba(128, 128, 128, 0.15); border-radius: 9px; padding: 1px 8px; }
QLabel[chip="penalty"] { border: 1px solid %4; background: rgba(217, 83, 79, 0.22); border-radius: 9px; padding: 1px 8px; }
QLabel[badge="good"] { border: 1px solid %2; color: %2; border-radius: 4px; padding: 0px 5px; font-weight: bold; }
QLabel[badge="warn"] { border: 1px solid %5; color: %5; border-radius: 4px; padding: 0px 5px; font-weight: bold; }
QLabel[badge="bad"] { border: 1px solid %4; color: %4; border-radius: 4px; padding: 0px 5px; font-weight: bold; }
QToolButton#leave_out_piece, QToolButton#leave_out_decoration { border: none; padding: 0px 2px; color: %1; }
QToolButton#leave_out_piece:hover, QToolButton#leave_out_decoration:hover { color: palette(highlight); }
QToolButton#leave_out_piece:checked, QToolButton#leave_out_decoration:checked { color: %4; font-weight: bold; }
QToolButton#leave_out_piece:disabled, QToolButton#leave_out_decoration:disabled { color: rgba(132, 132, 138, 0.3); }
QLabel[muted="true"] { color: %1; }
QLabel[tone="good"] { color: %2; font-weight: bold; }
QLabel[tone="bad"] { color: %4; font-weight: bold; }
QFrame#card_rule { border: none; border-top: 1px dashed rgba(128, 128, 128, 0.45); }
QLabel[covered="true"] { color: %2; }
QToolButton#by_piece { border: none; padding: 0px; color: %3; }
QFrame#cost_table_rule { border: none; border-top: 1px solid rgba(128, 128, 128, 0.25); }
)";
}

set_card::set_card(QWidget* parent) : QFrame(parent) {
    setObjectName("set_card");
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(12, 8, 12, 8);
    layout->setSpacing(6);
    header = new QWidget(this);
    header->setObjectName("card_header");
    header->setCursor(Qt::PointingHandCursor);
    layout->addWidget(header);
    header_line = new QHBoxLayout(header);
    header_line->setContentsMargins(0, 0, 0, 0);
    header_line->setSpacing(10);
}

void set_card::keep_header_text(const QString& text) {
    header_parts.append(text);
}

void set_card::keep_live_text(const QLabel* label) {
    live_parts.push_back(label);
}

void set_card::end_header() {
    arrow = card_parts::muted_label("▸", header);
    header_line->addWidget(arrow);
}

QString set_card::style_sheet() {
    const QPalette palette = QApplication::palette();
    return STYLE.arg(muted_colour(palette).name(), good_colour(palette).name(), link_colour(palette).name(), bad_colour(palette).name(), warn_colour(palette).name())
        .arg(CARD_TINT)
        .arg(CARD_HOVER_TINT);
}

QString set_card::header_text() const {
    QStringList parts = header_parts;
    for (const QLabel* label : live_parts) {
        parts.append(label->text());
    }
    return parts.join("  ");
}

QString set_card::cost_text() const {
    const set_body* built = findChild<set_body*>();
    return is_open() && built != nullptr ? built->cost_text() : QString();
}

QString set_card::weapon_text() const {
    const set_body* built = findChild<set_body*>();
    return is_open() && built != nullptr ? built->weapon_text() : QString();
}

bool set_card::is_open() const {
    return body != nullptr && !body->isHidden();
}

void set_card::toggle() {
    if (body == nullptr) {
        body = build_body();
        body->hide();
        layout()->addWidget(body);
        body_built();
    }
    body->setVisible(body->isHidden());
    arrow->setText(is_open() ? "▾" : "▸");
    toggled();
}

void set_card::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton && header->geometry().contains(event->position().toPoint())) {
        event->accept();
        return;
    }
    QFrame::mousePressEvent(event);
}

void set_card::mouseReleaseEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton && header->geometry().contains(event->position().toPoint())) {
        toggle();
        event->accept();
        return;
    }
    QFrame::mouseReleaseEvent(event);
}
