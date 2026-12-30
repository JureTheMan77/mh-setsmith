#include "sharpness_bar.h"

#include <QPainter>

#include "sharpness_drawing.h"

sharpness_bar::sharpness_bar(QWidget* parent) : QWidget(parent) {
    setFixedSize(sharpness_size());
    setAccessibleName(qtTrId("stat.sharpness"));
}

void sharpness_bar::set_sharpness(const std::array<int, 7>& new_lengths, const int new_change) {
    lengths = new_lengths;
    change = new_change;
    update();
}

void sharpness_bar::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    QRect bar(QPoint(), sharpness_bar_size());
    bar.moveTop((height() - bar.height()) / 2);
    const bool dark = palette().color(QPalette::Window).lightness() < palette().color(QPalette::WindowText).lightness();
    draw_sharpness(painter, bar, lengths, change, dark);
}
