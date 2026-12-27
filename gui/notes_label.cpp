#include "notes_label.h"

#include <utility>

#include <QPainter>

#include "card_parts.h"
#include "note_drawing.h"

notes_label::notes_label(std::vector<QColor> new_notes, std::shared_ptr<const game_icons> new_icons, QWidget* parent)
    : QWidget(parent), notes(std::move(new_notes)), icons(card_parts::or_none(std::move(new_icons))) {
    setFixedSize(notes_size(notes.size()));
}

void notes_label::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    draw_notes(painter, rect(), notes, *icons);
}
