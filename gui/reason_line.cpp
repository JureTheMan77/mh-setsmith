#include "reason_line.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QToolButton>
#include <QVBoxLayout>

#include "card_colours.h"
#include "details_text.h"
#include "tinted_label.h"

reason_line::reason_line(QWidget* parent) : QWidget(parent) {
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(2);
    auto* row = new QHBoxLayout();
    sentence = new tinted_label(bad_colour, this);
    sentence->setObjectName("reason_sentence");
    sentence->setWordWrap(true);
    row->addWidget(sentence, 1);
    toggle = new QToolButton(this);
    toggle->setObjectName("reason_toggle");
    toggle->setAutoRaise(true);
    connect(toggle, &QToolButton::clicked, this, [this] { show_details(details->isHidden()); });
    row->addWidget(toggle, 0, Qt::AlignTop);
    layout->addLayout(row);
    details = new details_text(this);
    details->setObjectName("reason_details");
    details->hide();
    layout->addWidget(details);
    hide();
}

void reason_line::show_details(const bool open) {
    details->setVisible(open);
    toggle->setText(open ? qtTrId("notice.hide-details") : qtTrId("notice.details"));
}

void reason_line::show_reason(const notices::notice_text& text, const notice_kind kind) {
    sentence->set_colour(kind == notice_kind::error ? bad_colour : muted_colour);
    sentence->setText(QString::fromStdString(text.get_sentence()));
    details->setPlainText(QString::fromStdString(text.get_details()));
    toggle->setVisible(!text.get_details().empty());
    show_details(false);
    show();
}

void reason_line::clear() {
    hide();
}

void reason_line::keep_on_one_line() {
    sentence->setWordWrap(false);
}
