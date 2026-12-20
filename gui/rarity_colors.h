#ifndef SETSMITH_RARITY_COLORS_H
#define SETSMITH_RARITY_COLORS_H

#include <QColor>

// the colour the game gives the icon of a piece of rarity 1 to 10, any other rarity gets the colour of 1, as read from the EBOOT
[[nodiscard]] QColor rarity_color(int rarity);

#endif //SETSMITH_RARITY_COLORS_H
