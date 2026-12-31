#include "reference_thing.h"

#include <utility>

namespace {
    // the picture of a zone and of a quest without a large monster is the map every hunter gets
    const std::string MAP_ITEM = "Map";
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
        case reference_kind::quest:
        case reference_kind::large_monster:
        case reference_kind::small_monster:
        case reference_kind::zone: break;
    }
    return std::nullopt;
}

thing_look look_of(const reference_data& data, const user_data::reference_subject& subject) {
    if (const std::optional<shown_thing> thing = thing_of(subject)) {
        return {data.get_game(), data.get_icons(), *thing};
    }
    const user_data::reference_book& book = data.get_book();
    const auto pictured = [&data, &book](const std::string& name, const int creature) {
        return thing_look(QString::fromStdString(name), [icons = data.get_icons(), icon = book.creature(creature).get_icon()](const int size, const qreal ratio) { return icons->monster(icon, size, ratio); });
    };
    const auto mapped = [&data](const std::string& name) {
        const std::pair<int, int> look = data.get_game().item_look(data.get_game().find_item(MAP_ITEM).value_or(0)).value_or(std::pair(0, 0xFFFFFF));
        return thing_look(QString::fromStdString(name), [icons = data.get_icons(), look](const int size, const qreal ratio) { return icons->item(look.first, QColor::fromRgb(static_cast<QRgb>(look.second)), size, ratio); });
    };
    if (subject.get_kind() == user_data::reference_kind::zone) {
        return mapped(book.zone(subject.get_id()).get_name());
    }
    if (subject.get_kind() != user_data::reference_kind::quest) {
        return pictured(book.creature(subject.get_id()).get_name(), subject.get_id());
    }
    const user_data::quest_page& quest = book.quest(subject.get_id());
    // the large ones come first
    if (!quest.get_creatures().empty() && book.creature(quest.get_creatures().front().get_creature_id()).is_large()) {
        return pictured(quest.get_texts().get_name(), quest.get_creatures().front().get_creature_id());
    }
    return mapped(quest.get_texts().get_name());
}
