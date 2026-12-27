#ifndef SETSMITH_GAME_ICONS_H
#define SETSMITH_GAME_ICONS_H

#include <map>
#include <memory>
#include <optional>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include <QColor>
#include <QIcon>
#include <QImage>
#include <QPixmap>

#include "data_structures/armor_piece_type.h"
#include "data_structures/weapon_class.h"
#include "search_session/icon_image.h"

// the icons setsmith-import cut from the game, in the colour the window asks for
class game_icons {
private:
    // white and grey, by name and size 24 or 16, monsters 36
    std::map<std::pair<std::string, int>, QImage> images;
    // tinted ones by name, colour, size and ratio, only on the GUI thread like every pixmap
    mutable std::map<std::tuple<std::string, QRgb, int, qreal>, QPixmap> drawn;

    // from the picture of this size
    [[nodiscard]] QPixmap draw(const std::string& name, int stored, const QColor& colour, int size, qreal ratio) const;
    // from the size the game takes for it
    [[nodiscard]] QPixmap draw(const std::string& name, const QColor& colour, int size, qreal ratio) const;

public:
    explicit game_icons(const std::vector<user_data::icon_image>& icons);

    // the empty set of no game, its icons are blank
    [[nodiscard]] static std::shared_ptr<const game_icons> none();

    // false for the empty set of no game, whose icons are blank
    [[nodiscard]] bool has_icons() const {
        return !images.empty();
    }

    [[nodiscard]] QPixmap piece(data_structures::armor_piece_type type, const QColor& colour, int size, qreal ratio) const;

    // nothing is the game's icon of no weapon
    [[nodiscard]] QPixmap weapon(std::optional<data_structures::weapon_class> kind, const QColor& colour, int size, qreal ratio) const;

    [[nodiscard]] QPixmap decoration(const QColor& colour, int size, qreal ratio) const;

    // the item icon of this number, ITEM.ICON
    [[nodiscard]] QPixmap item(int icon, const QColor& colour, int size, qreal ratio) const;

    // the picture of a monster in the colours of the game, MONSTER.ICON
    [[nodiscard]] QPixmap monster(int icon, int size, qreal ratio) const;

    // the note of a hunting horn, as high as the size and three quarters as wide
    [[nodiscard]] QPixmap note(const QColor& colour, int size, qreal ratio) const;

    // the mark of poison, sleep or paralysis in the colours of the game, in the middle of a square of 20 like the drawn icons
    [[nodiscard]] QIcon status(const std::string& name) const;

    // an ore, the icon that stands for all materials
    [[nodiscard]] QPixmap material(const QColor& colour, int size, qreal ratio) const;
};

// the picture in the middle of a square of 20, with whole pixels at both sizes; a null one leaves the square empty
[[nodiscard]] QIcon whole_pixel_icon(const QImage& image);

#endif //SETSMITH_GAME_ICONS_H
