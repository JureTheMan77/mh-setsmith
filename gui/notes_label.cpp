#include "notes_label.h"

#include <utility>

#include <QPainter>

#include "card_colours.h"
#include "note_drawing.h"

notes_label::notes_label(std::vector<QColor> new_notes, QWidget* parent) : QWidget(parent), notes(std::move(new_notes)) {
    setFixedSize(notes_size(notes.size()));
}

void notes_label::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    draw_notes(painter, rect(), notes, muted_colour(palette()));
}
