#include "tinted_label.h"

#include <QApplication>

tinted_label::tinted_label(const colour_of colour, QWidget* parent) : tinted_label(QString(), colour, parent) {
}

tinted_label::tinted_label(const QString& text, const colour_of colour, QWidget* parent) : QLabel(text, parent), colour(colour) {
    refresh_colours();
}

void tinted_label::set_colour(const colour_of new_colour) {
    colour = new_colour;
    refresh_colours();
}

void tinted_label::refresh_colours() {
    QPalette tinted = palette();
    tinted.setColor(QPalette::WindowText, colour(QApplication::palette(), surface::window));
    setPalette(tinted);
}
