#include "song_effects.h"

#include <algorithm>
#include <utility>

#include "low_health.h"
#include "threshold_ids.h"

namespace user_data {
    namespace {
        // cut to a whole number as the game does it
        int times(const int value, const double factor) {
            return static_cast<int>(static_cast<float>(value) * static_cast<float>(factor));
        }

        // how much of the boosted number the plain one is
        double share(const double without, const double with) {
            return with > 0 ? without / with : 1;
        }

        double element_of(const attacker& weapon) {
            double sum = 0;
            for (const attribute_value& one : weapon.get_attributes()) {
                sum += is_status(one.get_kind()) ? 0 : one.get_value();
            }
            return sum;
        }
    }

    bool can_play(const std::vector<int>& notes, const song& one) {
        return std::ranges::all_of(one.get_notes(), [&](const int note) { return std::ranges::contains(notes, note); });
    }

    std::set<int> song_effects(const attacker& weapon, const move_book& book) {
        using namespace song_effect;
        std::set<int> out;
        for (const song& one : book.get_songs()) {
            const int effect = one.get_effect();
            if ((effect == movement || effect == attack_low || effect == attack_high || effect == element) && can_play(weapon.get_notes(), one)) {
                out.insert(effect);
            }
        }
        if (out.contains(attack_high)) {
            out.erase(attack_low);
        }
        return out;
    }

    attacker with_songs(const attacker& weapon, const std::set<int>& effects, const move_book& book) {
        int attack = weapon.get_attack();
        std::vector<attribute_value> attributes = weapon.get_attributes();
        std::set<int> thresholds = weapon.get_thresholds();
        for (const int effect : effects) {
            if (effect == song_effect::movement) {
                thresholds.insert(threshold_ids::esp);
            }
            else if (effect == song_effect::element) {
                for (attribute_value& one : attributes) {
                    if (!is_status(one.get_kind())) {
                        one = attribute_value(one.get_kind(), times(one.get_value(), book.get("song.power", effect)));
                    }
                }
            }
            else {
                attack = times(attack, book.get("song.power", effect));
            }
        }
        return {weapon.get_class(), attack, weapon.get_affinity(), std::move(attributes), weapon.get_sharpness(), std::move(thresholds), weapon.get_shells(), weapon.get_notes()};
    }

    damage_split split_songs(const damage_split& damage, const attacker& without, const attacker& with) {
        const double attack = share(attack_in_fight(without), attack_in_fight(with));
        const double element = share(element_of(without), element_of(with));
        damage_split out;
        for (std::size_t place = 0; place < damage_source_count; place++) {
            const auto source = static_cast<damage_source>(place);
            const double other = damage.get_other(source);
            const double raw = damage.get(source) - other;
            out.add(source, raw * attack);
            out.add(damage_source::songs, raw * (1 - attack));
            out.add_other(source, other * element);
            out.add_other(damage_source::songs, other * (1 - element));
        }
        return out;
    }
} // user_data
