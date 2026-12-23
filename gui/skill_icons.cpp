#include "skill_icons.h"

#include <utility>

#include "rarity_colors.h"

skill_icons::skill_icons(const user_data::loaded_game* game, std::shared_ptr<const game_icons> icons) : icons(std::move(icons)) {
    if (game != nullptr) {
        looks = user_data::skill_looks_of(*game);
    }
}

QIcon skill_icons::icon_of(const std::string& threshold) const {
    if (icons == nullptr || !icons->has_icons()) {
        return {};
    }
    const auto look = looks.find(threshold);
    if (look == looks.end()) {
        return {};
    }
    QIcon icon;
    for (const qreal ratio : {1.0, 2.0}) {
        const std::optional<int> colour = look->second.get_decoration_colour();
        icon.addPixmap(colour.has_value() ? icons->decoration(QColor::fromRgb(static_cast<QRgb>(*colour)), SIZE, ratio)
                                          : icons->piece(data_structures::armor_piece_type::PLATE, rarity_color(look->second.get_piece_rarity()), SIZE, ratio));
    }
    return icon;
}
