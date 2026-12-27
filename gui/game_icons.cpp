#include "game_icons.h"

#include <cmath>
#include <format>
#include <utility>

#include <QPainter>

namespace {
    // the game draws the 16 pixel icons below 21 pixels
    constexpr int SMALL_BELOW = 21;

    std::string piece_name(const data_structures::armor_piece_type type) {
        switch (type) {
            case data_structures::armor_piece_type::HELMET: return "helmet";
            case data_structures::armor_piece_type::PLATE: return "plate";
            case data_structures::armor_piece_type::GAUNTLETS: return "gauntlets";
            case data_structures::armor_piece_type::WAIST: return "waist";
            default: return "leggings";
        }
    }
}

game_icons::game_icons(const std::vector<user_data::icon_image>& icons) {
    for (const user_data::icon_image& icon : icons) {
        const QImage image(reinterpret_cast<const uchar*>(icon.get_pixels().data()), icon.get_width(), icon.get_height(), 4 * icon.get_width(), QImage::Format_RGBA8888);
        // a deep copy, the bytes belong to the game data
        images.emplace(std::pair{icon.get_name(), icon.get_size()}, image.convertToFormat(QImage::Format_ARGB32));
    }
}

std::shared_ptr<const game_icons> game_icons::none() {
    static const auto empty = std::make_shared<const game_icons>(std::vector<user_data::icon_image>());
    return empty;
}

QPixmap game_icons::draw(const std::string& name, const int stored, const QColor& colour, const int size, const qreal ratio) const {
    const auto key = std::tuple{name, colour.rgba(), size, ratio};
    if (const auto kept = drawn.find(key); kept != drawn.end()) {
        return kept->second;
    }
    const int pixels = std::max(1, static_cast<int>(std::lround(size * ratio)));
    const auto found = images.find({name, stored});
    QImage out;
    if (found == images.end()) {
        out = QImage(pixels, pixels, QImage::Format_ARGB32);
        out.fill(Qt::transparent);
    }
    else {
        QImage tinted = found->second.copy();
        for (int y = 0; y < tinted.height(); y++) {
            auto* line = reinterpret_cast<QRgb*>(tinted.scanLine(y));
            for (int x = 0; x < tinted.width(); x++) {
                const QRgb pixel = line[x];
                line[x] = qRgba(qRed(pixel) * colour.red() / 255, qGreen(pixel) * colour.green() / 255, qBlue(pixel) * colour.blue() / 255, qAlpha(pixel) * colour.alpha() / 255);
            }
        }
        // whole pixels first, so that the pixel art stays sharp, the rest smooth
        const int whole = std::max(1, pixels / tinted.height());
        out = tinted.scaled(tinted.width() * whole, tinted.height() * whole, Qt::IgnoreAspectRatio, Qt::FastTransformation);
        if (out.height() != pixels) {
            out = out.scaledToHeight(pixels, Qt::SmoothTransformation);
        }
    }
    QPixmap pixmap = QPixmap::fromImage(out);
    pixmap.setDevicePixelRatio(ratio);
    drawn.emplace(key, pixmap);
    return pixmap;
}

QPixmap game_icons::draw(const std::string& name, const QColor& colour, const int size, const qreal ratio) const {
    return draw(name, size < SMALL_BELOW ? 16 : 24, colour, size, ratio);
}

QPixmap game_icons::piece(const data_structures::armor_piece_type type, const QColor& colour, const int size, const qreal ratio) const {
    return draw(piece_name(type), colour, size, ratio);
}

QPixmap game_icons::weapon(const std::optional<data_structures::weapon_class> kind, const QColor& colour, const int size, const qreal ratio) const {
    return draw(kind.has_value() ? std::format("weapon_{}", std::to_underlying(kind.value())) : std::string("no_weapon"), colour, size, ratio);
}

QPixmap game_icons::decoration(const QColor& colour, const int size, const qreal ratio) const {
    return draw("decoration", colour, size, ratio);
}

QPixmap game_icons::item(const int icon, const QColor& colour, const int size, const qreal ratio) const {
    return draw(std::format("item_{}", icon), colour, size, ratio);
}

QPixmap game_icons::monster(const int icon, const int size, const qreal ratio) const {
    constexpr int stored = 36;
    return draw(std::format("monster_{}", icon), stored, Qt::white, size, ratio);
}

QPixmap game_icons::note(const QColor& colour, const int size, const qreal ratio) const {
    return draw("note", colour, size, ratio);
}

QIcon whole_pixel_icon(const QImage& image) {
    constexpr int square = 20;
    QIcon icon;
    for (const int scale : {1, 2}) {
        QPixmap pixmap(square * scale, square * scale);
        pixmap.fill(Qt::transparent);
        if (!image.isNull()) {
            const QSize size = image.size() * scale;
            QPainter painter(&pixmap);
            painter.drawImage(QRect((pixmap.width() - size.width()) / 2, (pixmap.height() - size.height()) / 2, size.width(), size.height()), image);
        }
        icon.addPixmap(pixmap);
    }
    return icon;
}

QIcon game_icons::status(const std::string& name) const {
    const auto found = images.find({name, 16});
    return whole_pixel_icon(found != images.end() ? found->second : QImage());
}

QPixmap game_icons::material(const QColor& colour, const int size, const qreal ratio) const {
    // ITEM.ICON of the ores
    constexpr int ore_icon = 27;
    return item(ore_icon, colour, size, ratio);
}
