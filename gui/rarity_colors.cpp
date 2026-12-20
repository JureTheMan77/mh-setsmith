#include "rarity_colors.h"

#include <array>

QColor rarity_color(const int rarity) {
    // EBOOT of FUComplete 1.4.0: byte 0x08938454 + rarity - 1 picks a word 0x00RRGGBB at 0x08938414, rarities 1 to 3 share one
    static constexpr std::array<QRgb, 10> colors = {
        0xEFEFE9, 0xEFEFE9, 0xEFEFE9, 0x73CB8D, 0xED93A4, 0x96B5FD, 0xFF985D, 0xFF5D5D, 0xFFD35D, 0xAC5CC0,
    };
    const int index = rarity >= 1 && rarity <= 10 ? rarity - 1 : 0;
    return QColor::fromRgb(colors.at(index));
}
