#include "bowgun_shots.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "added_shots.h"
#include "class_plan.h"
#include "low_health.h"
#include "named_moves.h"
#include "poison_state.h"
#include "shot_damage.h"
#include "shot_reach.h"
#include "threshold_ids.h"

namespace user_data {
    namespace {
        // one ammo in this bowgun, all of it for one pull of the trigger
        struct ready_ammo {
            const ammo* kind;
            double frames;
            double reload;
            int clip;
            bool once; // it is loaded once and for all
            damage_split damage;
            std::vector<int> doses; // of poison
        };

        // everything the hunter carries of one ammo, or as much as the fight takes
        struct ammo_supply {
            std::string name;
            double count;
            double frames; // with the reloads
            damage_split damage;
            int clip;
            bool once;
        };

        // the poison ammo of the fight, spread so that the poison goes on
        struct poisoned_part {
            double frames = 0;
            int reloads = 0;
            damage_split damage{};
            std::vector<fired_shots> fired{};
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
                return cut(std::max(1, cut(one.get_value() * (attack_in_fight(weapon) / 100.0) * rapid)) * raised);
            }
            return std::max(1, cut(cut(one.get_value() * raised) * rapid));
        }

        damage_split damage_of(const attacker& weapon, const target& monster, const shot_aim& aim, const ammo& one, const double rapid, const move_book& book) {
            const double factor = rapid * skill_of(weapon, one, book);
            const int element = element_of(weapon, one, rapid, book);
            damage_split out;
            for (const aimed_hits& hits : aim.get_hits()) {
                const shot_hit hit(one.get_power(), factor, hits.get_power(), book.get("bowgun.damage"), one.get_kind(), element);
                out.add(shot_damage(weapon, monster.get_parts().at(hits.get_part()), hit, damage_source::ammo, book), hits.get_count());
            }
            const blast& explosion = one.get_blast();
            if (explosion.get_count() > 0) {
                // Artillery raises only an explosion with fire, the bombs of Clust S have none
                const double artillery = explosion.get_fire() > 0 ? artillery_of(weapon, book) : 1;
                double fire = 0;
                for (const auto& [part, share] : aim.get_blast()) {
                    fire += share * cut(cut(explosion.get_fire() * artillery) * (monster.get_parts().at(part).get_element(weapon_attribute::fire) / 100.0));
                }
                out.add(damage_source::ammo, explosion.get_count() * (cut(explosion.get_power() * artillery) + fire));
            }
            return out;
        }

        // of the best aim at the part, nothing when this ammo cannot hit it
        std::optional<damage_split> best_damage(const attacker& weapon, const target& monster, const std::size_t part, const ammo& one, const double rapid, const move_book& book) {
            std::optional<damage_split> out;
            for (const shot_aim& aim : monster.get_aims().ammo_at(part, one, weapon.get_gun()->get_shot_speed(), weapon.get_gun()->get_shot_reach())) {
                if (damage_split damage = damage_of(weapon, monster, aim, one, rapid, book); !out || damage.get_total() > out->get_total()) {
                    out = std::move(damage);
                }
            }
            return out;
        }

        // with the moment before the next shot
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
            const std::vector<weapon_move>& moves = book.moves_of(weapon.get_class());
            return frames_between(moves, name, "idle") + frames_between(moves, "idle", name);
        }

        // the recoil does not matter to it
        double rapid_frames(const attacker& weapon, const rapid_fire& rapid, const move_book& book) {
            constexpr int slow_pace = 2;
            const std::vector<weapon_move>& moves = book.moves_of(weapon.get_class());
            const std::string slow = rapid.get_pace() == slow_pace ? "_slow" : "";
            return frames_between(moves, "rapid_first" + slow, "idle") + (rapid.get_shots() - 2) * frames_between(moves, "rapid_next" + slow, "idle")
                   + frames_between(moves, "rapid_last_" + std::to_string(rapid.get_pace()), "idle") + frames_between(moves, "idle", "shot_weak");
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
            const std::vector<weapon_move>& moves = book.moves_of(weapon.get_class());
            return frames_between(moves, "idle", "reload") + frames_at_speed(moves, "reload", "idle", speed);
        }

        // 0x09B6B670, all the shots of rapid fire carry it
        std::vector<int> doses_of(const attacker& weapon, const loaded_ammo& loaded, const ammo& one, const move_book& book) {
            if (one.get_kind() != weapon_attribute::poison) {
                return {};
            }
            constexpr int strongest = 255;
            const int raised = std::min(strongest, cut(one.get_value() * (weapon.has(threshold_ids::status_up) ? book.get("shot.status_up") : 1)));
            if (!loaded.get_rapid()) {
                return {raised};
            }
            return std::vector<int>(static_cast<std::size_t>(loaded.get_rapid()->get_shots()), cut(raised * loaded.get_rapid()->get_factor()));
        }

        std::optional<ready_ammo> ready(const attacker& weapon, const target& monster, const std::size_t part, const loaded_ammo& loaded, const move_book& book) {
            const ammo& one = book.get_shots().ammo_of(loaded.get_ammo_id());
            const std::optional<rapid_fire>& rapid = loaded.get_rapid();
            const std::optional<damage_split> of_one = best_damage(weapon, monster, part, one, rapid ? rapid->get_factor() : 1, book);
            if (!of_one) {
                return std::nullopt;
            }
            damage_split damage;
            damage.add(*of_one, rapid ? rapid->get_shots() : 1);
            // Auto-Reload keeps the clip full, but rapid fire empties it all the same
            return ready_ammo{&one,
                              rapid ? rapid_frames(weapon, *rapid, book) : recoil_frames(weapon, one, book),
                              reload_frames(weapon, one, book),
                              loaded.get_clip() + (weapon.has(threshold_ids::capacity_up) ? 1 : 0),
                              weapon.has(threshold_ids::auto_reload) && !rapid,
                              damage,
                              doses_of(weapon, loaded, one, book)};
        }

        ammo_supply supply_of(const ready_ammo& one) {
            double count = 0;
            double frames = fight_frames;
            if (one.kind->get_carried()) {
                count = *one.kind->get_carried();
                frames = count * one.frames + (one.once ? 1 : std::ceil(count / one.clip)) * one.reload;
            }
            else {
                count = one.once ? (fight_frames - one.reload) / one.frames : fight_frames / (one.frames + one.reload / one.clip);
            }
            damage_split damage;
            damage.add(one.damage, count);
            return {one.kind->get_name(), count, frames, damage, one.clip, one.once};
        }

        // Up to every shot that begins a new poison. When nothing more can build up the hunter shoots something else until the poison is over.
        std::vector<poisoned_part> poisoned_parts(const std::vector<ready_ammo>& ammo, const monster_poison& poison) {
            std::vector<poisoned_part> out;
            poisoned_part now;
            poison_state state(poison);
            double at = 0;
            for (const ready_ammo& one : ammo) {
                if (one.doses.empty()) {
                    continue;
                }
                now.fired.emplace_back(one.kind->get_name(), 0, 0, damage_split());
                int in_clip = 0;
                for (int shot = 1; shot <= one.kind->get_carried().value_or(0); shot++) {
                    if (const double next = state.next_use(at); next > at) {
                        at = next;
                        in_clip = 0;
                    }
                    const double load = in_clip == 0 ? one.reload : 0;
                    if (at + load + one.frames > fight_frames) {
                        return out;
                    }
                    now.reloads += in_clip == 0 ? 1 : 0;
                    in_clip = (in_clip == 0 ? one.clip : in_clip) - (one.once ? 0 : 1);
                    const double before = state.get_damage();
                    for (const int value : one.doses) {
                        state.give(at + load, value);
                    }
                    const double more = state.get_damage() - before;
                    at += load + one.frames;
                    now.frames += load + one.frames;
                    damage_split sum = one.damage;
                    sum.add(damage_source::poison, more);
                    now.damage.add(sum);
                    sum.add(now.fired.back().get_damage());
                    now.fired.back() = fired_shots(one.kind->get_name(), 0, shot, sum);
                    if (more > 0) {
                        out.push_back(now);
                    }
                }
            }
            return out;
        }

        double rate_of(const ammo_supply& one) {
            return one.damage.get_total() / one.frames;
        }

        // the rest of the time goes to the ammo that does the most in it
        damage_result shot_out(const poisoned_part& poisoned, const std::vector<ammo_supply>& supplies, const std::size_t part) {
            constexpr double instant = 1e-6;
            damage_split whole = poisoned.damage;
            std::vector<fired_shots> fired = poisoned.fired;
            int reloads = poisoned.reloads;
            double left = fight_frames - poisoned.frames;
            for (const ammo_supply& one : supplies) {
                if (left < instant) {
                    break;
                }
                if (std::ranges::contains(poisoned.fired, one.name, &fired_shots::get_name)) {
                    continue;
                }
                const double share = std::min(1.0, left / one.frames);
                damage_split sum;
                sum.add(one.damage, share);
                whole.add(sum);
                fired.emplace_back(one.name, 0, one.count * share, sum);
                reloads += one.once ? 1 : static_cast<int>(std::ceil(one.count * share / one.clip - instant));
                left -= one.frames * share;
            }
            return {whole, {}, part, 0, false, 0, std::move(fired), reloads};
        }
    }

    std::optional<damage_result> bowgun_shots(const attacker& weapon, const target& monster, const std::size_t part, const move_book& book, const int low) {
        if (!monster.get_aims().can_hit(part)) {
            return std::nullopt;
        }
        std::vector<ready_ammo> ammo;
        std::vector<ammo_supply> supplies;
        for (const loaded_ammo& loaded : weapon.get_gun()->get_ammo()) {
            if (loaded.is_from_skill() && !adds_ammo(weapon.get_thresholds(), loaded.get_ammo_id())) {
                continue;
            }
            // Sleep S does no damage at all
            const user_data::ammo& kind = book.get_shots().ammo_of(loaded.get_ammo_id());
            if (kind.get_power() > 0 && reach_of_ammo(weapon, kind) > low) {
                if (std::optional<ready_ammo> one = ready(weapon, monster, part, loaded, book)) {
                    supplies.push_back(supply_of(*one));
                    ammo.push_back(std::move(*one));
                }
            }
        }
        std::ranges::stable_sort(supplies, std::greater{}, rate_of);
        damage_result best = shot_out({}, supplies, part);
        if (const std::optional<monster_poison> poison = monster.get_poison_before_rank()) {
            // the strongest first
            std::ranges::stable_sort(ammo, std::greater{}, &ready_ammo::doses);
            for (const poisoned_part& one : poisoned_parts(ammo, *poison)) {
                damage_result other = shot_out(one, supplies, part);
                if (other.get_damage().get_total() > best.get_damage().get_total()) {
                    best = std::move(other);
                }
            }
        }
        return best;
    }
} // user_data
