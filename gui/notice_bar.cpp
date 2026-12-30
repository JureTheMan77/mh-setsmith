#include "notice_bar.h"

#include <QApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QStyle>
#include <QToolButton>
#include <QVBoxLayout>

#include "details_text.h"
#include "notice_colours.h"

using namespace Qt::Literals::StringLiterals;

namespace {
    constexpr int ICON_SIZE = 16;

    QStyle::StandardPixmap icon_of(const notice_kind kind) {
        switch (kind) {
        case notice_kind::error:
            return QStyle::SP_MessageBoxCritical;
        case notice_kind::warning:
            return QStyle::SP_MessageBoxWarning;
        case notice_kind::info:
            break;
        }
        return QStyle::SP_MessageBoxInformation;
    }
}

notice_bar::notice_bar(QWidget* parent) : QFrame(parent) {
    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(10, 8, 8, 8);
    icon = new QLabel(this);
    icon->setObjectName("notice_icon");
    layout->addWidget(icon, 0, Qt::AlignTop);
    auto* texts = new QVBoxLayout();
    sentence = new QLabel(this);
    sentence->setObjectName("notice_sentence");
    sentence->setWordWrap(true);
    sentence->setTextInteractionFlags(Qt::TextSelectableByMouse);
    texts->addWidget(sentence);
    details = new details_text(this);
    details->setObjectName("notice_details");
    details->hide();
    texts->addWidget(details);
    layout->addLayout(texts, 1);
    toggle = new QToolButton(this);
    toggle->setObjectName("notice_toggle");
    toggle->setAutoRaise(true);
    connect(toggle, &QToolButton::clicked, this, [this] { show_details(details->isHidden()); });
    layout->addWidget(toggle, 0, Qt::AlignTop);
    action = new QPushButton(this);
    action->setObjectName("notice_action");
    connect(action, &QPushButton::clicked, this, &notice_bar::action_clicked);
    layout->addWidget(action, 0, Qt::AlignTop);
    close = new QToolButton(this);
    close->setObjectName("notice_close");
    close->setAutoRaise(true);
    close->setText(u"✕"_s);
    connect(close, &QToolButton::clicked, this, [this] {
        hide();
        Q_EMIT closed();
    });
    layout->addWidget(close, 0, Qt::AlignTop);
    hide();
}

void notice_bar::show_details(const bool open) {
    details->setVisible(open);
    toggle->setText(open ? qtTrId("notice.hide-details") : qtTrId("notice.details"));
}

void notice_bar::show_notice(const notice_kind kind, const notices::notice_text& text, const QString& action_text) {
    shown_kind = kind;
    apply_colours();
    icon->setPixmap(style()->standardIcon(icon_of(kind), nullptr, this).pixmap(ICON_SIZE, ICON_SIZE));
    sentence->setText(QString::fromStdString(text.get_sentence()));
    details->setPlainText(QString::fromStdString(text.get_details()));
    toggle->setVisible(!text.get_details().empty());
    show_details(false);
    action->setText(action_text);
    action->setVisible(!action_text.isEmpty());
    close->setVisible(kind != notice_kind::error);
    show();
}

void notice_bar::apply_colours() {
    // the application palette, the bar's own one is coloured by its sheet
    const notice_colours colours = notice_colours::of(shown_kind, QApplication::palette());
    setStyleSheet(u"notice_bar { background: %1; border: 1px solid %2; border-radius: 5px; } notice_bar QLabel, notice_bar QToolButton, notice_bar QTextEdit { color: %3; }"_s
                      .arg(colours.get_ground().name(), colours.get_border().name(), colours.get_text().name()));
}

void notice_bar::refresh_colours() {
    apply_colours();
}

void notice_bar::clear() {
    hide();
}

notice_kind notice_bar::kind() const {
    return shown_kind;
}

void notice_bar::set_action_enabled(const bool enabled) {
    action->setEnabled(enabled);
}
