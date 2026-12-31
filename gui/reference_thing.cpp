#include "reference_thing.h"

#include <utility>

namespace {
    // the picture of a quest is the map every hunter gets
    const std::string QUEST_ITEM = "Map";
}

std::optional<shown_thing> thing_of(const user_data::reference_subject& subject) {
    using user_data::gear_kind;
    using user_data::gear_ref;
    using user_data::reference_kind;
    switch (subject.get_kind()) {
        case reference_kind::material: return subject.get_id();
        case reference_kind::decoration: return gear_ref(gear_kind::decoration, subject.get_id());
        case reference_kind::armor: return gear_ref(gear_kind::piece, subject.get_id());
        case reference_kind::weapon: return gear_ref(gear_kind::weapon, subject.get_id());
        case reference_kind::quest: break;
    }
    return std::nullopt;
}

thing_look look_of(const reference_data& data, const user_data::reference_subject& subject) {
    if (const std::optional<shown_thing> thing = thing_of(subject)) {
        return {data.get_game(), data.get_icons(), *thing};
    }
    const std::pair<int, int> look = data.get_game().item_look(data.get_game().find_item(QUEST_ITEM).value_or(0)).value_or(std::pair(0, 0xFFFFFF));
    return {QString::fromStdString(data.get_book().quest(subject.get_id()).get_texts().get_name()), [icons = data.get_icons(), look](const int size, const qreal ratio) {
                return icons->item(look.first, QColor::fromRgb(static_cast<QRgb>(look.second)), size, ratio);
            }};
}
