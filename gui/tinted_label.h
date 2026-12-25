#ifndef SETSMITH_TINTED_LABEL_H
#define SETSMITH_TINTED_LABEL_H

#include <QColor>
#include <QLabel>
#include <QPalette>

#include "card_colours.h"
#include "recolourable.h"

// a colour of the window, worked out from a palette
using colour_of = QColor (*)(const QPalette&, surface);

// a label whose text takes a colour of the window from the application palette
class tinted_label : public QLabel, public recolourable {
    Q_OBJECT

private:
    colour_of colour;

public:
    tinted_label(colour_of colour, QWidget* parent);

    tinted_label(const QString& text, colour_of colour, QWidget* parent);

    void set_colour(colour_of new_colour);

    void refresh_colours() override;
};

#endif //SETSMITH_TINTED_LABEL_H
