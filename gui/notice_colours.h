//
// The colours of a notice: its hue over the window, a border and text that reach WCAG AA on it.
//

#ifndef SETSMITH_NOTICE_COLOURS_H
#define SETSMITH_NOTICE_COLOURS_H

#include <QColor>
#include <QPalette>

#include "notice_kind.h"

class notice_colours {
private:
    QColor ground;
    QColor border;
    QColor text;

    notice_colours(QColor ground, QColor border, QColor text);

public:
    [[nodiscard]] static notice_colours of(notice_kind kind, const QPalette& palette);

    [[nodiscard]] const QColor& get_ground() const {
        return ground;
    }

    [[nodiscard]] const QColor& get_border() const {
        return border;
    }

    [[nodiscard]] const QColor& get_text() const {
        return text;
    }
};

#endif //SETSMITH_NOTICE_COLOURS_H
