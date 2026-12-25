#include "icons.h"

#include <algorithm>
#include <array>
#include <string_view>

#include <QImage>

namespace {
    // a mark of 12 by 16 like the ones the game has for the statuses: # is the black edge, a the colour, b the second colour
    using pixel_rows = std::array<std::string_view, 16>;

    constexpr pixel_rows FIRE = {
        "............",
        "....###.....",
        "....#a##....",
        "....#aa##...",
        "...##aaa#...",
        "..##aaaa##..",
        "..#aaaaaa##.",
        ".##aabaaaa#.",
        ".#aabbaaaa#.",
        ".#aabbbaba#.",
        ".#aabbbbba#.",
        ".#aabbbbaa#.",
        ".##aabbaa##.",
        "..##aaaa##..",
        "...######...",
        "............",
    };

    constexpr pixel_rows WATER = {
        "............",
        ".....##.....",
        ".....##.....",
        "....#aa#....",
        "....#aa#....",
        "...#aaaa#...",
        "...#aaaa#...",
        "..#aaaaaa#..",
        "..#abaaaa#..",
        ".#abbaaaaa#.",
        ".#abbaaaaa#.",
        ".#abbbaaaa#.",
        ".##abbaaa##.",
        "..##aaaa##..",
        "...######...",
        "............",
    };

    constexpr pixel_rows THUNDER = {
        "......#####.",
        ".....##aaa#.",
        "....##aaa##.",
        "....#aaa##..",
        "...##aa##...",
        "..##aaa####.",
        "..#aaaaaaa#.",
        "..#####aa##.",
        "....##aa##..",
        "....#aa##...",
        "...##a##....",
        "...#aa#.....",
        "...#a##.....",
        "...###......",
        "............",
        "............",
    };

    constexpr pixel_rows ICE = {
        "............",
        "............",
        "....####....",
        "....#aa#....",
        ".####aa####.",
        ".#aa#aa#aa#.",
        ".##aaaaaa##.",
        "..##abba##..",
        "..##abba##..",
        ".##aaaaaa##.",
        ".#aa#aa#aa#.",
        ".####aa####.",
        "....#aa#....",
        "....####....",
        "............",
        "............",
    };

    constexpr pixel_rows DRAGON = {
        "......###...",
        ".....##a####",
        "...###aa##a#",
        "..##a#aa#aa#",
        ".##aa#aa#aa#",
        ".#aa#aa#aa##",
        ".#aa#aa#aa#.",
        ".#aa#aa#aa#.",
        "##aa#aa#aa#.",
        "#aa#aa#aa##.",
        "#aa#aa#aa#..",
        "#aa#aa#a##..",
        "#a##aa###...",
        "####a##.....",
        "...###......",
        "............",
    };

    // the key is 10 wide
    constexpr pixel_rows KEY = {
        "..........",
        "...####...",
        "..#aaaa#..",
        ".#aa##aa#.",
        ".#a#..#a#.",
        ".#a#..#a#.",
        ".#aa##aa#.",
        "..#aaaa#..",
        "...#aa#...",
        "...#aa#...",
        "...#aa##..",
        "...#aaaa#.",
        "...#aa##..",
        "...#aaaa#.",
        "...#####..",
        "..........",
    };

    constexpr pixel_rows LOCK = {
        "..........",
        "..........",
        "..........",
        "..........",
        "...####...",
        "..#bbbb#..",
        ".#b####b#.",
        ".#b#..#b#.",
        ".#b#..#b#.",
        "##########",
        "#aaaaaaaa#",
        "#aaa##aaa#",
        "#aaa##aaa#",
        "#aaaaaaaa#",
        "#aaaaaaaa#",
        "##########",
    };

    constexpr pixel_rows LITTLE_LOCK = {
        ".......",
        ".......",
        ".......",
        ".......",
        ".......",
        ".......",
        ".......",
        ".......",
        "..###..",
        ".#bbb#.",
        ".#b#b#.",
        "#######",
        "#aaaaa#",
        "#aa#aa#",
        "#aaaaa#",
        "#######",
    };

    // whole pixels, a screen between two sizes gets the smaller one
    QPixmap small_mark(const QImage& image, const qreal ratio) {
        const int scale = std::max(1, static_cast<int>(ratio));
        QPixmap pixmap = QPixmap::fromImage(image.scaled(image.size() * scale));
        pixmap.setDevicePixelRatio(scale);
        return pixmap;
    }

    QImage image_of(const pixel_rows& rows, const QColor& first, const QColor& second = {}) {
        QImage image(static_cast<int>(rows.front().size()), static_cast<int>(rows.size()), QImage::Format_ARGB32);
        image.fill(Qt::transparent);
        for (int y = 0; y < image.height(); y++) {
            const std::string_view row = rows.at(static_cast<std::size_t>(y));
            for (int x = 0; x < image.width(); x++) {
                const char pixel = row.at(static_cast<std::size_t>(x));
                if (pixel != '.') {
                    image.setPixelColor(x, y, pixel == '#' ? QColor(Qt::black) : pixel == 'a' ? first : second);
                }
            }
        }
        return image;
    }

    QIcon mark_of(const pixel_rows& rows, const QColor& first, const QColor& second = {}) {
        return whole_pixel_icon(image_of(rows, first, second));
    }
}

QIcon element_icon(const element kind) {
    switch (kind) {
    case element::fire:
        return mark_of(FIRE, QColor(0xF0, 0x46, 0x1E), QColor(0xFF, 0xC8, 0x28));
    case element::water:
        return mark_of(WATER, QColor(0x2E, 0x82, 0xF0), QColor(0xA0, 0xD2, 0xFF));
    case element::thunder:
        return mark_of(THUNDER, QColor(0xFF, 0xE1, 0x14));
    case element::ice:
        return mark_of(ICE, QColor(0x6E, 0xD2, 0xF5), QColor(0xE6, 0xFA, 0xFF));
    case element::dragon:
        return mark_of(DRAGON, QColor(0xA0, 0x5A, 0xE6));
    }
    return {};
}

QPixmap key_mark(const qreal ratio) {
    return small_mark(image_of(KEY, QColor(0xF5, 0xC5, 0x32)), ratio);
}

QPixmap lock_mark(const bool little, const qreal ratio) {
    return small_mark(image_of(little ? LITTLE_LOCK : LOCK, QColor(0xF5, 0xC5, 0x32), QColor(0xD8, 0xD8, 0xD8)), ratio);
}

QIcon attribute_icon(const user_data::weapon_attribute kind, const game_icons& icons) {
    using user_data::weapon_attribute;
    switch (kind) {
    case weapon_attribute::fire:
        return element_icon(element::fire);
    case weapon_attribute::water:
        return element_icon(element::water);
    case weapon_attribute::thunder:
        return element_icon(element::thunder);
    case weapon_attribute::dragon:
        return element_icon(element::dragon);
    case weapon_attribute::ice:
        return element_icon(element::ice);
    case weapon_attribute::poison:
        return icons.status("poison");
    case weapon_attribute::paralysis:
        return icons.status("paralysis");
    case weapon_attribute::sleep:
        return icons.status("sleep");
    }
    return {};
}
