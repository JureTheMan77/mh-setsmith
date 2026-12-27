#include "thing_look.h"

#include <algorithm>
#include <tuple>
#include <utility>

#include "game_icons.h"
#include "rarity_colors.h"
#include "user_data/weapon_paths.h"

namespace {
    using user_data::gear_kind;
    using user_data::gear_ref;
    using icon_drawer = std::function<QPixmap(int size, qreal ratio)>;

    std::pair<QString, icon_drawer> look_of(const user_data::loaded_game& game, const std::shared_ptr<const game_icons>& icons, const shown_thing& thing) {
        if (const int* item = std::get_if<int>(&thing)) {
            const std::pair<int, int> look = game.item_look(*item).value_or(std::pair(0, 0xFFFFFF));
            return {QString::fromStdString(game.item_name(*item).value_or("")), [icons, look](const int size, const qreal ratio) {
                        return icons->item(look.first, QColor::fromRgb(static_cast<QRgb>(look.second)), size, ratio);
                    }};
        }
        const gear_ref gear = std::get<gear_ref>(thing);
        const int id = gear.get_id();
        switch (gear.get_kind()) {
            case gear_kind::piece: {
                const auto& records = game.get_data().get_armor_pieces();
                const auto found = std::ranges::find_if(records, [id](const data_structures::armor_piece_record& record) { return record.get_piece()->get_id() == id; });
                return {QString::fromStdString(found->get_piece()->get_name()),
                        [icons, type = found->get_piece()->get_type(), colour = rarity_color(found->get_rarity())](const int size, const qreal ratio) {
                            return icons->piece(type, colour, size, ratio);
                        }};
            }
            case gear_kind::weapon: {
                const data_structures::weapon& weapon = user_data::weapon_by_id(game.get_weapons(), id);
                return {QString::fromStdString(weapon.get_name()),
                        [icons, kind = weapon.get_class(), colour = rarity_color(game.weapon_rarity_of(id))](const int size, const qreal ratio) {
                            return icons->weapon(kind, colour, size, ratio);
                        }};
            }
            case gear_kind::decoration: break;
        }
        return {QString::fromStdString(game.get_decoration_lookup().at(id).get_name()),
                [icons, colour = QColor::fromRgb(static_cast<QRgb>(game.decoration_colour_of(id).value_or(0xFFFFFF)))](const int size, const qreal ratio) {
                    return icons->decoration(colour, size, ratio);
                }};
    }
}

thing_look::thing_look(const user_data::loaded_game& game, const std::shared_ptr<const game_icons>& icons, const shown_thing& thing) {
    std::tie(name, icon) = look_of(game, icons, thing);
}
