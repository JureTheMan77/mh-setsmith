#include "reference_thing.h"

#include <set>
#include <string_view>
#include <utility>

namespace {
    // the picture of a zone and of a quest that wants no monster is the map every hunter gets
    const std::string MAP_ITEM = "Map";
}

std::optional<shown_thing> thing_of(const user_data::reference_subject& subject) {
    using user_data::gear_kind;
    using user_data::gear_ref;
    using user_data::reference_kind;
    const auto gear = [&subject](const gear_kind kind) -> shown_thing { return gear_ref(kind, subject.get_id()); };
    switch (subject.get_kind()) {
        case reference_kind::material: return shown_thing(subject.get_id());
        case reference_kind::decoration: return gear(gear_kind::decoration);
        case reference_kind::armor: return gear(gear_kind::piece);
        case reference_kind::weapon: return gear(gear_kind::weapon);
        case reference_kind::quest:
        case reference_kind::large_monster:
        case reference_kind::small_monster:
        case reference_kind::zone:
        case reference_kind::vendor: break;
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
    if (subject.get_kind() == user_data::reference_kind::vendor) {
        const std::string_view name = user_data::vendor_name(static_cast<user_data::vendor>(subject.get_id()));
        return {QString::fromUtf8(name), nullptr};
    }
    if (subject.get_kind() == user_data::reference_kind::zone) {
        return mapped(book.zone(subject.get_id()).get_name());
    }
    if (subject.get_kind() != user_data::reference_kind::quest) {
        return pictured(book.creature(subject.get_id()).get_name(), subject.get_id());
    }
    const user_data::quest_page& quest = book.quest(subject.get_id());
    if (!quest.get_targets().empty()) {
        return pictured(quest.get_texts().get_name(), quest.get_targets().front().get_creature_id());
    }
    return mapped(quest.get_texts().get_name());
}

std::vector<thing_look> more_targets_of(const reference_data& data, const user_data::reference_subject& subject) {
    std::vector<thing_look> out;
    if (subject.get_kind() != user_data::reference_kind::quest) {
        return out;
    }
    std::set<int> seen;
    for (const user_data::quest_target& target : data.get_book().quest(subject.get_id()).get_targets()) {
        if (seen.insert(target.get_creature_id()).second && seen.size() > 1) {
            out.push_back(look_of(data, data.get_book().subject_of_creature(target.get_creature_id())));
        }
    }
    return out;
}
