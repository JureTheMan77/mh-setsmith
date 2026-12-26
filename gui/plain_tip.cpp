#include "plain_tip.h"

#include <QLabel>
#include <QVBoxLayout>

#include "card_parts.h"

namespace {
    constexpr int WIDEST = 480;
}

plain_tip::plain_tip(const QString& text, QWidget* parent) : tip_window(false, parent) {
    setObjectName("plain_tip");
    rows()->setContentsMargins(PADDING - 2, 4, PADDING - 2, 4);
    QLabel* label = card_parts::text_label(text, this);
    if (label->sizeHint().width() > WIDEST) {
        label->setWordWrap(true);
        label->setFixedWidth(WIDEST);
    }
    rows()->addWidget(label);
    for (const QString& line : text.split('\n')) {
        add_text_line(line);
    }
}
