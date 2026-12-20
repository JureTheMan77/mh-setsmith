#include "empty_state.h"

#include <utility>

#include <QApplication>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

#include "card_colours.h"
#include "tinted_label.h"

empty_state::empty_state(QWidget* parent) : QWidget(parent) {
    auto* layout = new QVBoxLayout(this);
    layout->setSpacing(6);
    layout->addStretch(1);
    icon = new QLabel(this);
    icon->setObjectName("empty_icon");
    icon->setAlignment(Qt::AlignCenter);
    layout->addWidget(icon);
    title = new QLabel(this);
    title->setObjectName("empty_title");
    title->setAlignment(Qt::AlignCenter);
    QFont larger = title->font();
    larger.setPointSizeF(larger.pointSizeF() * 1.25);
    larger.setWeight(QFont::DemiBold);
    title->setFont(larger);
    layout->addWidget(title);
    line = new tinted_label(muted_colour, this);
    line->setObjectName("empty_line");
    line->setAlignment(Qt::AlignCenter);
    line->setWordWrap(true);
    layout->addWidget(line);
    action = new QPushButton(this);
    action->setObjectName("empty_action");
    action->hide();
    connect(action, &QPushButton::clicked, this, &empty_state::action_clicked);
    layout->addWidget(action, 0, Qt::AlignCenter);
    layout->addStretch(1);
}

void empty_state::show_state(icon_drawer new_draw_icon, const QString& title_text, const QString& line_text, const QString& action_text) {
    draw_icon = std::move(new_draw_icon);
    refresh_colours();
    title->setText(title_text);
    line->setText(line_text);
    line->setVisible(!line_text.isEmpty());
    action->setText(action_text);
    action->setVisible(!action_text.isEmpty());
}

void empty_state::refresh_colours() {
    const QPixmap picture = draw_icon ? draw_icon(muted_colour(QApplication::palette()), ICON_SIZE, devicePixelRatioF()) : QPixmap();
    icon->setPixmap(picture);
    icon->setVisible(!picture.isNull());
}
