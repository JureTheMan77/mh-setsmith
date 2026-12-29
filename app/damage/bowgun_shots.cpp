#include "bowgun_shots.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "added_shots.h"
#include "low_health.h"
#include "named_moves.h"
#include "shot_damage.h"
#include "shot_reach.h"
#include "threshold_ids.h"

namespace user_data {
    namespace {
        // what one pull of the trigger builds up
        struct status_dose {
            std::optional<status_kind> kind; // poison without one
            double value;
        };

        // one ammo in this bowgun, all of it for one pull of the trigger
        struct ready_ammo {
            const ammo* kind;
            double frames;
            double reload;
            int clip;
            bool once; // it is loaded once and for all
            damage_split damage;
            damage_split first; // a single hit
            std::optional<status_dose> dose;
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
                // Artillery raises the explosion of Crag S, not the bombs of Clust S
                const double artillery = explosion.get_count() == 1 ? artillery_of(weapon, book) : 1;
                double reached = aim.get_from_ground();
                double fire = 0;
                for (const auto& [part, share] : aim.get_blast()) {
                    reached += share;
                    fire += share * cut(cut(explosion.get_fire() * artillery) * (monster.get_parts().at(part).get_element(weapon_attribute::fire) / 100.0));
                }
                out.add(damage_source::ammo, explosion.get_count() * reached * cut(explosion.get_power() * artillery));
                out.add_other(damage_source::ammo, explosion.get_count() * fire);
            }
            return out;
        }

        // the best aim at the part, nothing when this ammo cannot hit it
        const shot_aim* best_aim(const attacker& weapon, const target& monster, const std::size_t part, const ammo& one, const double rapid, const move_book& book) {
            const shot_aim* out = nullptr;
            double most = 0;
            for (const shot_aim& aim : monster.get_aims().ammo_at(part, one, *weapon.get_gun())) {
                if (const double damage = damage_of(weapon, monster, aim, one, rapid, book).get_total(); out == nullptr || damage > most) {
                    out = &aim;
                    most = damage;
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

        // 0x09B6B670, all the shots of rapid fire carry it. An explosion stuns, 0x09C3E448.
        std::optional<status_dose> dose_of(const attacker& weapon, const target& monster, const shot_aim& aim, const loaded_ammo& loaded, const ammo& one, const move_book& book) {
            const double shots = loaded.get_rapid() ? loaded.get_rapid()->get_shots() : 1;
            if (one.get_blast().get_stun() > 0) {
                double value = 0;
                for (const auto& [part, share] : aim.get_blast()) {
                    value += share * (one.get_blast().get_stun() * monster.get_parts().at(part).get_stun() / 100);
                }
                return status_dose{status_kind::stun, value * one.get_blast().get_count() * shots};
            }
            if (!one.get_kind() || !is_status(*one.get_kind())) {
                return std::nullopt;
            }
            constexpr int strongest = 255;
            const int raised = std::min(strongest, cut(one.get_value() * (weapon.has(threshold_ids::status_up) ? book.get("shot.status_up") : 1)));
            const int value = loaded.get_rapid() ? cut(raised * loaded.get_rapid()->get_factor()) : raised;
            const std::optional<status_kind> kind = one.get_kind() == weapon_attribute::poison ? std::nullopt : std::optional(one.get_kind() == weapon_attribute::sleep ? status_kind::sleep : status_kind::paralysis);
            return status_dose{kind, value * shots};
        }

        std::optional<ready_ammo> ready(const attacker& weapon, const target& monster, const std::size_t part, const loaded_ammo& loaded, const move_book& book) {
            const ammo& one = book.get_shots().ammo_of(loaded.get_ammo_id());
            const std::optional<rapid_fire>& rapid = loaded.get_rapid();
            const double factor = rapid ? rapid->get_factor() : 1;
            const shot_aim* aim = best_aim(weapon, monster, part, one, factor, book);
            if (aim == nullptr) {
                return std::nullopt;
            }
            damage_split damage;
            damage.add(damage_of(weapon, monster, *aim, one, factor, book), rapid ? rapid->get_shots() : 1);
            const aimed_hits& hit = aim->get_hits().front();
            // the explosion comes later than the hit
            const shot_aim single({aimed_hits(hit.get_arrow(), hit.get_part(), hit.get_power(), std::min(hit.get_count(), 1.0))});
            damage_split first = damage_of(weapon, monster, single, one, factor, book);
            if (one.get_blast().get_count() > 0) {
                first = damage_split();
            }
            // Auto-Reload keeps the clip full, but rapid fire empties it all the same
            return ready_ammo{&one,
                              rapid ? rapid_frames(weapon, *rapid, book) : recoil_frames(weapon, one, book),
                              reload_frames(weapon, one, book),
                              loaded.get_clip() + (weapon.has(threshold_ids::capacity_up) ? 1 : 0),
                              weapon.has(threshold_ids::auto_reload) && !rapid,
                              damage,
                              first,
                              dose_of(weapon, monster, *aim, loaded, one, book)};
        }

        ammo_supply supply_of(const ready_ammo& one, const double time) {
            double count = 0;
            double frames = time;
            if (one.kind->get_carried()) {
                count = *one.kind->get_carried();
                frames = count * one.frames + (one.once ? 1 : std::ceil(count / one.clip)) * one.reload;
            }
            else {
                count = one.once ? (time - one.reload) / one.frames : time / (one.frames + one.reload / one.clip);
            }
            damage_split damage;
            damage.add(one.damage, count);
            return {one.kind->get_name(), count, frames, damage, one.clip, one.once};
        }

        double rate_of(const ammo_supply& one) {
            return one.damage.get_total() / one.frames;
        }

        // the rest of the time goes to the ammo that does the most in it
        damage_result shot_out(const std::vector<ready_ammo>& ammo, const std::size_t part, const double time, const std::set<std::string>& gone) {
            constexpr double instant = 1e-6;
            std::vector<ammo_supply> supplies;
            for (const ready_ammo& one : ammo) {
                // Sleep S does no damage at all
                if (one.kind->get_power() > 0 && !gone.contains(one.kind->get_name())) {
                    supplies.push_back(supply_of(one, time));
                }
            }
            std::ranges::stable_sort(supplies, std::greater{}, rate_of);
            damage_split whole;
            std::vector<fired_shots> fired;
            int reloads = 0;
            double left = time;
            for (const ammo_supply& one : supplies) {
                if (left < instant) {
                    break;
                }
                const double share = std::min(1.0, left / one.frames);
                damage_split sum;
                sum.add(one.damage, share);
                whole.add(sum);
                fired.emplace_back(one.name, 0, one.count * share, sum);
                reloads += one.once ? 1 : static_cast<int>(std::ceil(one.count * share / one.clip - instant));
                left -= one.frames * share;
            }
            return {whole, {}, part, 0, false, 0, std::move(fired), reloads, time};
        }

        // all that can hit the option, by the place in the bowgun
        std::vector<std::optional<ready_ammo>> ammo_at(const attacker& weapon, const target& monster, const aim_option& option, const move_book& book) {
            std::vector<std::optional<ready_ammo>> out;
            for (const loaded_ammo& loaded : weapon.get_gun()->get_ammo()) {
                const bool has = !loaded.is_from_skill() || adds_ammo(weapon.get_thresholds(), loaded.get_ammo_id());
                out.push_back(has && reach_of_ammo(weapon, book.get_shots().ammo_of(loaded.get_ammo_id())) > option.low ? ready(weapon, monster, option.part, loaded, book) : std::nullopt);
            }
            return out;
        }
    }

    shooter bowgun_shots(const attacker& weapon, const target& monster, const std::vector<aim_option>& options, const move_book& book) {
        shooter out;
        std::vector<std::vector<std::optional<ready_ammo>>> found;
        for (const aim_option& one : options) {
            found.push_back(monster.get_aims().can_hit(one.part) ? ammo_at(weapon, monster, one, book) : std::vector<std::optional<ready_ammo>>(weapon.get_gun()->get_ammo().size()));
        }
        for (std::size_t place = 0; place < weapon.get_gun()->get_ammo().size(); place++) {
            const auto any = std::ranges::find_if(found, [&](const auto& ammo) { return ammo.at(place) && ammo.at(place)->dose; });
            if (any == found.end() || !minds(monster, any->at(place)->dose->kind)) {
                continue;
            }
            const ready_ammo& one = *any->at(place);
            // on average half of a clip is loaded for nothing
            const double of_shot = one.once ? 0 : one.reload / one.clip;
            load_shot shot = {one.kind->get_name(), 0, one.frames + of_shot, {}};
            std::vector<double> doses;
            for (const auto& ammo : found) {
                shot.damage.push_back(ammo.at(place) ? ammo.at(place)->damage : damage_split());
                doses.push_back(ammo.at(place) ? ammo.at(place)->dose->value : 0);
            }
            out.stock.supplies.push_back(one.kind->get_carried().value_or(0));
            out.stock.loads.push_back(load_of(one.dose->kind, out.stock.supplies.size() - 1, (one.reload - of_shot) / (one.once ? 1 : 2), shot, doses));
            out.loads.push_back(std::move(shot));
        }
        std::vector<std::vector<ready_ammo>> ammo;
        for (const auto& all : found) {
            std::vector<ready_ammo>& usable = ammo.emplace_back();
            std::vector<strong_hit>& strong = out.strong.emplace_back();
            for (const std::optional<ready_ammo>& one : all) {
                if (one) {
                    usable.push_back(*one);
                    strong.push_back(strong_shot(one->first, one->damage, one->frames));
                }
            }
        }
        out.usual = [&options, ammo = std::move(ammo)](const std::size_t option, const double frames, const std::set<std::string>& gone) {
            return ammo.at(option).empty() ? std::nullopt : std::optional(shot_out(ammo.at(option), options.at(option).part, frames, gone));
        };
        return out;
    }
} // user_data
