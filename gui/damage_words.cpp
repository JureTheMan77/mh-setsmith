#include "damage_words.h"

using namespace Qt::Literals::StringLiterals;

QString damage_about(const data_structures::weapon_class kind) {
    if (data_structures::is_bowgun(kind)) {
        return u"100 shots of Normal S Lv2 from the critical distance, no resistances"_s;
    }
    return kind == data_structures::weapon_class::bow ? u"100 shots at the best charge from the critical distance, no resistances"_s
                                                      : u"100 hits with an average attack, no resistances"_s;
}

shown_damage damage_of(const user_data::weapon_values& values) {
    using enum data_structures::weapon_class;
    // every blade counts the same
    return {values.get_damage_parts(), damage_about(values.get_reload() ? light_bowgun : values.get_shots().empty() ? great_sword : bow)};
}

QString affinity_tip(const user_data::weapon_in_set& weapon) {
    const int more = weapon.affinity_from_sharpness();
    return more > 0 ? u"+%1% from Sharpness +1"_s.arg(more) : QString();
}
