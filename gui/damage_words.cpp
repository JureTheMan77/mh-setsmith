#include "damage_words.h"

#include "damage/damage_parts.h"

using namespace Qt::Literals::StringLiterals;

QString damage_about(const user_data::target& monster) {
    return u"5 minutes of attacks on %1"_s.arg(monster.get_name().empty() ? u"a target without resistances"_s : QString::fromStdString(monster.get_name()));
}

shown_damage damage_of(const user_data::damage_result& result, const user_data::target& monster) {
    return {user_data::parts_of(result), damage_about(monster)};
}

QString affinity_tip(const user_data::weapon_in_set& weapon) {
    const int more = weapon.affinity_from_sharpness();
    return more > 0 ? u"+%1% from Sharpness +1"_s.arg(more) : QString();
}
