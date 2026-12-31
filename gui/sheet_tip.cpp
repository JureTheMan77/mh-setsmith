#include "sheet_tip.h"

#include <algorithm>
#include <utility>

#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QStringList>
#include <QVBoxLayout>

#include "card_colours.h"
#include "card_parts.h"
#include "icons.h"
#include "ratio_label.h"
#include "thing_look.h"
#include "tinted_label.h"

using namespace Qt::Literals::StringLiterals;

namespace {
    constexpr int ICON = 16;
    constexpr int GAP = 5;
    constexpr int VALUE_GAP = 16;
    // a description is not wrapped below this
    constexpr int TOLD_WIDTH = 360;
}

sheet_tip::sheet_tip(const shown_sheet& sheet, std::shared_ptr<const user_data::loaded_game> game_arg, std::shared_ptr<const game_icons> icons_arg, QWidget* parent)
    : tip_window(true, parent), game(std::move(game_arg)), icons(card_parts::or_none(std::move(icons_arg))) {
    setObjectName("sheet_tip");
    add_heads(sheet.get_heads());
    for (const sheet_part& part : sheet.get_parts()) {
        add_rule();
        add_part(part);
    }
    if (!sheet.get_told().isEmpty()) {
        add_rule();
        add_told(sheet.get_told());
    }
}

QWidget* sheet_tip::icon_label(const sheet_icon& icon, const int size) {
    const auto draw = [this, icon, size](const qreal ratio) {
        if (const auto* element = std::get_if<user_data::weapon_attribute>(&icon)) {
            return attribute_icon(*element, *icons).pixmap({size, size}, ratio);
        }
        return game != nullptr ? thing_look(*game, icons, std::get<int>(icon)).draw(size, ratio) : QPixmap();
    };
    return new ratio_label(draw, size, this);
}

void sheet_tip::add_heads(const std::vector<sheet_line>& heads) {
    QStringList told;
    for (const sheet_line& one : heads) {
        if (!told.isEmpty()) {
            head_row()->addWidget(new tinted_label(u"+"_s, muted_colour, this));
        }
        if (one.get_icon()) {
            head_row()->addWidget(icon_label(*one.get_icon(), card_parts::PIECE_ICON));
        }
        QLabel* title = card_parts::text_label(one.get_words(), this);
        QFont bold = title->font();
        bold.setBold(true);
        title->setFont(bold);
        head_row()->addWidget(title);
        told << one.get_words();
    }
    head_row()->addStretch(1);
    add_text_line(told.join(u" + "_s));
}

void sheet_tip::add_part(const sheet_part& part) {
    if (!part.get_heading().isEmpty()) {
        rows()->addWidget(new tinted_label(part.get_heading(), muted_colour, this));
        add_text_line(part.get_heading());
    }
    auto* grid = new QGridLayout();
    grid->setHorizontalSpacing(GAP);
    grid->setVerticalSpacing(2);
    grid->setColumnStretch(1, 1);
    grid->setColumnMinimumWidth(2, VALUE_GAP - 2 * GAP);
    for (const sheet_line& line : part.get_lines()) {
        const int row = grid->rowCount();
        if (line.get_icon()) {
            grid->addWidget(icon_label(*line.get_icon(), ICON), row, 0);
        }
        QLabel* words = line.get_tone() == sheet_tone::plain ? card_parts::text_label(line.get_words(), this)
                                                            : new tinted_label(line.get_words(), line.get_tone() == sheet_tone::good ? good_colour : bad_colour, this);
        grid->addWidget(words, row, 1);
        if (!line.get_value().isEmpty()) {
            grid->addWidget(new tinted_label(line.get_value(), muted_colour, this), row, 3, Qt::AlignRight | Qt::AlignVCenter);
        }
        add_text_line(line.get_value().isEmpty() ? line.get_words() : line.get_words() + u" | "_s + line.get_value());
    }
    rows()->addLayout(grid);
}

void sheet_tip::add_told(const QString& told) {
    auto* label = card_parts::text_label(told, this);
    const int width = std::max(TOLD_WIDTH, rows()->sizeHint().width() - 2 * PADDING);
    if (label->sizeHint().width() > width) {
        label->setWordWrap(true);
        label->setFixedWidth(width);
        label->setFixedHeight(label->heightForWidth(width));
    }
    rows()->addWidget(label);
    add_text_line(told);
}
