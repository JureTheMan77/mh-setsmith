#include "slot_row.h"

#include <utility>

#include <QPainter>

std::vector<QColor> slot_colours(const std::vector<int>& jewels, const user_data::loaded_game& game) {
    std::vector<QColor> out;
    for (const int id : jewels) {
        const QColor colour = QColor::fromRgb(static_cast<QRgb>(game.decoration_colour_of(id).value_or(0xFFFFFF)));
        for (int slot = 0; slot < game.get_decoration_lookup().at(id).get_slot_size(); slot++) {
            out.push_back(colour);
        }
    }
    return out;
}

slot_row::slot_row(const int total, std::vector<QColor> filled, std::shared_ptr<const game_icons> icons, QWidget* parent)
    : QWidget(parent), total(total), filled(std::move(filled)), icons(std::move(icons)) {
    // three slots wide, so that the columns line up
    setFixedSize(3 * STEP, STEP);
}

void slot_row::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    QColor outline = palette().color(QPalette::WindowText);
    outline.setAlphaF(0.55F);
    for (int index = 0; index < total; index++) {
        if (static_cast<std::size_t>(index) < filled.size()) {
            painter.drawPixmap(index * STEP, 0, icons->decoration(filled.at(static_cast<std::size_t>(index)), STEP, devicePixelRatioF()));
            continue;
        }
        painter.setPen(QPen(outline, 1.5));
        painter.setBrush(Qt::NoBrush);
        painter.drawEllipse(QPointF(STEP / 2.0 + index * STEP, height() / 2.0), 5.0, 5.0);
    }
}
