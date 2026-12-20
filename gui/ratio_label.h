#ifndef SETSMITH_RATIO_LABEL_H
#define SETSMITH_RATIO_LABEL_H

#include <functional>

#include <QLabel>
#include <QPixmap>

#include "recolourable.h"

// a square label whose pixmap is drawn for the device pixel ratio of its screen, and again for a new palette
class ratio_label : public QLabel, public recolourable {
private:
    std::function<QPixmap(qreal)> draw;

protected:
    bool event(QEvent* event) override;

public:
    ratio_label(std::function<QPixmap(qreal)> draw, int size, QWidget* parent);

    void refresh_colours() override;
};

#endif //SETSMITH_RATIO_LABEL_H
