#ifndef SETSMITH_FITTED_SCROLL_AREA_H
#define SETSMITH_FITTED_SCROLL_AREA_H

#include <QScrollArea>

// a scroll area that asks for the width its widget has now, QScrollArea keeps the first one
class fitted_scroll_area : public QScrollArea {
public:
    using QScrollArea::QScrollArea;
    [[nodiscard]] QSize sizeHint() const override;
};

#endif //SETSMITH_FITTED_SCROLL_AREA_H
