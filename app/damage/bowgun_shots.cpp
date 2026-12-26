#include "bowgun_shots.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "class_plan.h"
#include "named_moves.h"
#include "shot_damage.h"
#include "threshold_ids.h"

namespace user_data {
    namespace {
        // everything the hunter carries of one ammo, or as much as the fight takes
        struct ammo_supply {
            std::string name;
            double count;
            double frames; // with the reloads
            damage_split damage;
        };

        int cut(const double value) {
            return static_cast<int>(static_cast<float>(value));
        }

        double artillery_of(const attacker& weapon, const move_book& book) {
            return weapon.has(threshold_ids::gunnery_master) ? book.get("artillery.crag") : weapon.has(threshold_ids::gunnery_king) ? book.get("artillery_god.crag") : 1;
        }

        // a skill for the damage of Normal, Pierce and Pellet S, in the order of AMMO
        double skill_of(const attacker& weapon, const ammo& one, const move_book& book) {
            constexpr int first_pierce = 3;
            constexpr int first_pellet = 6;
            constexpr int first_other = 9;
            if (one.get_id() >= first_other) {
                return 1;
            }
            return shot_skill(weapon, one.get_id() < first_pierce ? 0 : one.get_id() < first_pellet ? 2 : 1, book);
        }

        // the game cuts it after every step
        int element_of(const attacker& weapon, const ammo& one, const double rapid, const move_book& book) {
            if (!one.get_kind() || is_status(*one.get_kind())) {
                return 0;
            }
            constexpr int first_raised = 15; // Pellet S has a little water of its own
            const double raised = one.get_id() >= first_raised && weapon.has(threshold_ids::element_up) ? book.get("shot.element_up") : 1;
            if (one.is_by_attack()) {
                return cut(std::max(1, cut(one.get_value() * (weapon.get_attack() / 100.0) * rapid)) * raised);
            }
            return std::max(1, cut(cut(one.get_value() * raised) * rapid));
        }

        damage_split damage_of(const attacker& weapon, const target& monster, const std::size_t part, const ammo& one, const double rapid, const move_book& book) {
            const shot_hit hit(one.get_power(), rapid * skill_of(weapon, one, book), one.has_critical_distance(), book.get("bowgun.damage"), one.get_kind(), element_of(weapon, one, rapid, book));
            damage_split out = shot_damage(weapon, monster, part, hit, one.is_ricochet() ? 1 : one.get_most_hits(), damage_source::ammo, book);
            const blast& explosion = one.get_blast();
            if (explosion.get_count() > 0) {
                // Artillery raises only an explosion with fire, the bombs of Clust S have none
                const double artillery = explosion.get_fire() > 0 ? artillery_of(weapon, book) : 1;
                const int fire = cut(cut(explosion.get_fire() * artillery) * (monster.get_parts().at(part).get_element(weapon_attribute::fire) / 100.0));
                out.add(damage_source::ammo, explosion.get_count() * (cut(explosion.get_power() * artillery) + fire));
            }
            return out;
        }

        double recoil_frames(const attacker& weapon, const ammo& one, const move_book& book) {
            int recoil = one.get_recoil();
            if (weapon.has(threshold_ids::auto_reload)) {
                recoil += static_cast<int>(book.get("bowgun.recoil_auto_reload"));
            }
            else {
                recoil -= weapon.get_gun()->get_recoil();
                recoil += weapon.has_silencer() ? static_cast<int>(book.get("bowgun.recoil_silencer")) : 0;
                recoil += static_cast<int>(weapon.has(threshold_ids::recoil_2) ? book.get("bowgun.recoil_2") : weapon.has(threshold_ids::recoil_1) ? book.get("bowgun.recoil_1") : 0);
            }
            const std::string name = recoil < book.get("bowgun.weak_recoil") ? "shot_weak" : recoil < book.get("bowgun.medium_recoil") ? "shot_medium" : "shot_strong";
            return frames_between(book.moves_of(weapon.get_class()), name, "idle");
        }

        // the recoil does not matter to it
        double rapid_frames(const attacker& weapon, const rapid_fire& rapid, const move_book& book) {
            constexpr int slow_pace = 2;
            const std::vector<weapon_move>& moves = book.moves_of(weapon.get_class());
            const std::string slow = rapid.get_pace() == slow_pace ? "_slow" : "";
            return frames_between(moves, "rapid_first" + slow, "idle") + (rapid.get_shots() - 2) * frames_between(moves, "rapid_next" + slow, "idle")
                   + frames_between(moves, "rapid_last_" + std::to_string(rapid.get_pace()), "idle");
        }

        double reload_frames(const attacker& weapon, const ammo& one, const move_book& book) {
            constexpr int stored_from = 3; // the game keeps the speed from -3, WEAPON_BOWGUNS from 0
            constexpr int first_skill = 47;
            constexpr int last_skill = 52;
            int reload = one.get_reload() - (weapon.get_gun()->get_reload() - stored_from);
            for (int skill = first_skill; skill <= last_skill; skill++) {
                reload += weapon.has(skill) ? static_cast<int>(book.get("bowgun.reload_skill", skill)) : 0;
            }
            const double speed = reload < book.get("bowgun.fast_reload") ? book.get("bowgun.reload_speed_fast") : reload < book.get("bowgun.medium_reload") ? 1 : book.get("bowgun.reload_speed_slow");
            return frames_between(book.moves_of(weapon.get_class()), "reload", "idle") / speed;
        }

        ammo_supply supply_of(const attacker& weapon, const target& monster, const std::size_t part, const loaded_ammo& loaded, const move_book& book) {
            const ammo& one = book.get_shots().ammo_of(loaded.get_ammo_id());
            const std::optional<rapid_fire>& rapid = loaded.get_rapid();
            const double shot = rapid ? rapid_frames(weapon, *rapid, book) : recoil_frames(weapon, one, book);
            const double reload = reload_frames(weapon, one, book);
            const int clip = loaded.get_clip() + (weapon.has(threshold_ids::capacity_up) ? 1 : 0);
            // Auto-Reload keeps the clip full, but rapid fire empties it all the same
            const bool once = weapon.has(threshold_ids::auto_reload) && !rapid;
            damage_split damage = damage_of(weapon, monster, part, one, rapid ? rapid->get_factor() : 1, book);
            damage_split of_all;
            double count = 0;
            double frames = fight_frames;
            if (one.get_carried()) {
                count = *one.get_carried();
                frames = count * shot + (once ? 1 : std::ceil(count / clip)) * reload;
            }
            else {
                count = once ? (fight_frames - reload) / shot : fight_frames / (shot + reload / clip);
            }
            of_all.add(damage, count * (rapid ? rapid->get_shots() : 1));
            return {one.get_name(), count, frames, of_all};
        }

        double rate_of(const ammo_supply& one) {
            return one.damage.get_total() / one.frames;
        }
    }

    damage_result bowgun_shots(const attacker& weapon, const target& monster, const std::size_t part, const move_book& book) {
        std::vector<ammo_supply> supplies;
        for (const loaded_ammo& loaded : weapon.get_gun()->get_ammo()) {
            // Sleep S does no damage at all
            if (book.get_shots().ammo_of(loaded.get_ammo_id()).get_power() > 0) {
                supplies.push_back(supply_of(weapon, monster, part, loaded, book));
            }
        }
        std::ranges::stable_sort(supplies, std::greater{}, rate_of);
        damage_split whole;
        std::vector<fired_shots> fired;
        constexpr double instant = 1e-6;
        double left = fight_frames;
        for (const ammo_supply& one : supplies) {
            if (left < instant) {
                break;
            }
            const double share = std::min(1.0, left / one.frames);
            damage_split sum;
            sum.add(one.damage, share);
            whole.add(sum);
            fired.emplace_back(one.name, 0, one.count * share, sum);
            left -= one.frames * share;
        }
        return {whole, {}, part, 0, false, 0, std::move(fired)};
    }
} // user_data
