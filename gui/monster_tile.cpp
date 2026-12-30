#include "monster_tile.h"

#include <utility>

#include <QImage>
#include <QPainter>

#include "card_colours.h"

namespace {
    constexpr int ICON = 36;
    constexpr int EDGE = 5;
    constexpr int BAR = 3;
    constexpr int NAME_ROWS = 2;
    constexpr qreal NAME_SIZE = 0.87; // of the font of the window
    constexpr qreal GREY_OPACITY = 0.4;

    QPixmap without_colours(const QPixmap& picture) {
        QImage image = picture.toImage().convertToFormat(QImage::Format_ARGB32);
        for (int y = 0; y < image.height(); y++) {
            auto* line = reinterpret_cast<QRgb*>(image.scanLine(y));
            for (int x = 0; x < image.width(); x++) {
                const int grey = qGray(line[x]);
                line[x] = qRgba(grey, grey, grey, qAlpha(line[x]));
            }
        }
        QPixmap out = QPixmap::fromImage(image);
        out.setDevicePixelRatio(picture.devicePixelRatio());
        return out;
    }
}

monster_tile::monster_tile(const QString& name, const int icon, std::shared_ptr<const game_icons> icons, QWidget* parent)
    : QAbstractButton(parent), icons(std::move(icons)), icon(icon), width_in_row(0) {
    setText(name);
    QFont small = font();
    small.setPointSizeF(small.pointSizeF() * NAME_SIZE);
    setFont(small);
    width_in_row = least_width();
    setFocusPolicy(Qt::NoFocus);
    setAttribute(Qt::WA_Hover);
}

int monster_tile::least_width() const {
    return fontMetrics().averageCharWidth() * 15;
}

void monster_tile::set_width(const int width) {
    if (width != width_in_row) {
        width_in_row = width;
        updateGeometry();
    }
}

void monster_tile::show_status(const status wanted, const double done, const QString& why) {
    if (wanted == now && done == share && why.isEmpty()) {
        return;
    }
    now = wanted;
    share = done;
    setCursor(now == status::waiting ? Qt::PointingHandCursor : Qt::ArrowCursor);
    setToolTip(now == status::waiting ? qtTrId("fights.next") : why);
    update();
}

QSize monster_tile::sizeHint() const {
    return {width_in_row, EDGE + ICON + NAME_ROWS * fontMetrics().height() + BAR + EDGE};
}

QPixmap monster_tile::picture() const {
    const QPixmap out = icons->monster(icon, ICON, devicePixelRatioF());
    return now == status::waiting && !out.isNull() ? without_colours(out) : out;
}

void monster_tile::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    const QColor ground = palette().color(QPalette::Window);
    const QRectF frame = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
    const bool framed = now == status::running || now == status::failed;
    if (framed || (now == status::waiting && underMouse())) {
        const QColor hue = now == status::failed ? bad_colour(palette()) : highlight_colour(palette());
        painter.setPen(framed ? QPen(hue) : QPen(Qt::NoPen));
        painter.setBrush(blended(ground, hue, 0.15));
        painter.drawRoundedRect(frame, 4, 4);
    }
    painter.setOpacity(now == status::waiting ? GREY_OPACITY : 1);
    painter.drawPixmap(QPointF((width() - ICON) / 2, EDGE), picture());
    painter.setOpacity(1);
    painter.setPen(now == status::waiting ? muted_colour(palette()) : palette().color(QPalette::WindowText));
    painter.drawText(QRect(2, EDGE + ICON, width() - 4, NAME_ROWS * fontMetrics().height()), Qt::AlignHCenter | Qt::AlignTop | Qt::TextWordWrap, text());
    if (now == status::running) {
        const QRectF bar(EDGE, height() - EDGE - BAR + 1, width() - 2 * EDGE, BAR);
        painter.fillRect(bar, blended(ground, palette().color(QPalette::WindowText), 0.2));
        painter.fillRect(QRectF(bar.topLeft(), QSizeF(bar.width() * share, bar.height())), highlight_colour(palette()));
    }
}
