#include "creature_words.h"

#include <QStringList>

#include "damage/body_part.h"
#include "part_words.h"
#include "search_session/weapon_words.h"
#include "source_words.h"

using namespace Qt::Literals::StringLiterals;

namespace {
    using user_data::gain_way;

    QString with_number(const QString& words, const int number) {
        return number > 0 ? words + u" %1"_s.arg(number) : words;
    }

    // nothing for a cut or an impact
    std::optional<user_data::weapon_attribute> element_of(const user_data::hit_need need) {
        using user_data::hit_need;
        using user_data::weapon_attribute;
        switch (need) {
            case hit_need::cut:
            case hit_need::impact: return std::nullopt;
            case hit_need::fire: return weapon_attribute::fire;
            case hit_need::water: return weapon_attribute::water;
            case hit_need::thunder: return weapon_attribute::thunder;
            case hit_need::ice: return weapon_attribute::ice;
            case hit_need::dragon: return weapon_attribute::dragon;
        }
        return std::nullopt;
    }
}

QString creature_words::part_name(const int creature_id, const user_data::creature_page& creature, const int number) {
    if (creature.get_parts().size() == 1) {
        return qtTrId("part.body");
    }
    const std::vector<std::optional<user_data::body_part>> names = user_data::body_parts_of(creature_id);
    const auto place = static_cast<std::size_t>(number);
    return place < names.size() && names[place] ? part_word(*names[place]) : qtTrId("damage.part").arg(number + 1);
}

std::optional<user_data::weapon_attribute> creature_words::needed_element(const user_data::creature_break& one) {
    for (const user_data::hit_need need : one.get_needs()) {
        if (const auto element = element_of(need)) {
            return element;
        }
    }
    return std::nullopt;
}

QString creature_words::element_name(const user_data::weapon_attribute element) {
    return qtTrId("creature.element").arg(QString::fromStdString(user_data::attribute_name(element)));
}

QString creature_words::break_note(const user_data::creature_break& one) {
    using user_data::hit_need;
    QStringList needs;
    for (const hit_need need : one.get_needs()) {
        const auto element = element_of(need);
        needs << (element ? element_name(*element) : need == hit_need::cut ? qtTrId("creature.cut") : qtTrId("creature.impact"));
    }
    QStringList out;
    if (!needs.isEmpty()) {
        out << needs.join(u" + "_s).toLower();
    }
    if (one.get_below()) {
        out << qtTrId("creature.below-health").arg(*one.get_below());
    }
    if (one.is_all_of_them()) {
        out << qtTrId("creature.each-of-them");
    }
    if (one.is_falling_off()) {
        out << qtTrId("creature.falls-off");
    }
    return out.join(u", "_s);
}

QString creature_words::gain_name(const int creature_id, const user_data::creature_page& creature, const user_data::creature_gain& gain) {
    if (gain.get_way() == gain_way::capture) {
        return qtTrId("creature.capture");
    }
    if (gain.get_way() == gain_way::broken_part) {
        return with_number(qtTrId("creature.broken").arg(part_name(creature_id, creature, gain.get_part().value_or(0))), gain.get_number());
    }
    return gain_note(creature_id, creature, gain);
}

QString creature_words::gain_note(const int creature_id, const user_data::creature_page& creature, const user_data::creature_gain& gain) {
    const auto times = [&](const QString& place) { return gain.get_times() > 1 ? place + u" "_s + source_words::amount(gain.get_times()) : place; };
    switch (gain.get_way()) {
        case gain_way::body: return times(qtTrId("part.body"));
        case gain_way::tail: return times(qtTrId("part.tail"));
        case gain_way::back: return times(qtTrId("part.back"));
        case gain_way::feigned: return times(qtTrId("creature.feigned"));
        case gain_way::dropped: return with_number(qtTrId("creature.dropped"), gain.get_number());
        case gain_way::capture: return {};
        case gain_way::broken_part: return with_number(part_name(creature_id, creature, gain.get_part().value_or(0)), gain.get_number());
    }
    return {};
}

QString creature_words::ailment_name(const user_data::ailment kind) {
    using user_data::ailment;
    using user_data::weapon_attribute;
    switch (kind) {
        case ailment::poison: return QString::fromStdString(user_data::attribute_name(weapon_attribute::poison));
        case ailment::paralysis: return QString::fromStdString(user_data::attribute_name(weapon_attribute::paralysis));
        case ailment::sleep: return QString::fromStdString(user_data::attribute_name(weapon_attribute::sleep));
        case ailment::stun: return qtTrId("creature.stun");
    }
    return {};
}
