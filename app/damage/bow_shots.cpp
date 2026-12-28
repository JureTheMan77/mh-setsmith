#include "bow_shots.h"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "best_shares.h"
#include "class_plan.h"
#include "named_moves.h"
#include "poison.h"
#include "shot_damage.h"
#include "shot_reach.h"
#include "stamina.h"
#include "threshold_ids.h"

namespace user_data {
    namespace {
        bool takes_power(const attacker& weapon) {
            return weapon.get_coatings().has_power() || weapon.has(threshold_ids::power_coating);
        }

        bool takes_poison(const attacker& weapon) {
            return weapon.get_coatings().has_poison() || weapon.has(threshold_ids::poison_coating);
        }

        constexpr int charge_frames = 30; // of one level, 0x09BB1DA8 divides by it
        constexpr int kinds_in_group = 5; // Rapid, Scatter and Pierce 1 to 5

        // one charge, its shot and the pause before the next one
        struct charged_shot {
            int charge;
            double frames;
            double stamina; // it takes, below 0 what it gives
            damage_split plain;
            damage_split powered;
            damage_split poisoned; // without the poison, the coating takes the place of the element
            std::vector<int> doses; // of every arrow that hits, with Poison Coating
        };

        // the poisoned shots at the start of the fight
        struct poisoned_start {
            double frames = 0;
            double stamina = 0; // it takes
            damage_split damage{};
            std::vector<fired_shots> fired{};
        };

        // the game counts the frames times the skill and cuts them
        int frames_of(const attacker& weapon, const int charge, const move_book& book) {
            const float speed = weapon.has(threshold_ids::focus)        ? static_cast<float>(book.get("focus.charge"))
                                : weapon.has(threshold_ids::distracted) ? static_cast<float>(book.get("distracted.charge"))
                                                                        : 1.0F;
            int frames = 0;
            while (static_cast<int>(static_cast<float>(frames) * speed) < charge * charge_frames) {
                frames++;
            }
            return frames;
        }

        damage_split damage_of(const attacker& weapon, const target& monster, const shot_aim& aim, const int charge, const double coating, const bool with_element, const move_book& book) {
            const int kind = weapon.get_shots().at(static_cast<std::size_t>(charge)).get_kind();
            std::optional<weapon_attribute> attribute;
            int element = 0;
            if (with_element && !weapon.get_attributes().empty()) {
                attribute = weapon.get_attributes().front().get_kind();
                element = std::max(1, static_cast<int>(static_cast<float>(weapon.get_attributes().front().get_value()) * static_cast<float>(book.get("bow.element", charge))));
            }
            const double factor = book.get("bow.attack", charge) * coating * shot_skill(weapon, kind / kinds_in_group, book);
            const std::vector<arrow>& arrows = book.get_shots().arrows_of(kind);
            damage_split out;
            for (const aimed_hits& one : aim.get_hits()) {
                const shot_hit hit(arrows.at(one.get_arrow()).get_power(), factor, one.get_power(), 1, attribute, element);
                out.add(shot_damage(weapon, monster.get_parts().at(one.get_part()), hit, damage_source::arrows, book), one.get_count());
            }
            return out;
        }

        // the best one for this bow and coating, nothing when the shot cannot hit the part
        const shot_aim* aim_of(const attacker& weapon, const target& monster, const std::size_t part, const int charge, const double coating, const bool with_element, const move_book& book) {
            const shot_aim* out = nullptr;
            double most = 0;
            for (const shot_aim& one : monster.get_aims().arrows_at(part, weapon.get_shots().at(static_cast<std::size_t>(charge)).get_kind(), charge, book)) {
                if (const double damage = damage_of(weapon, monster, one, charge, coating, with_element, book).get_total(); out == nullptr || damage > most) {
                    out = &one;
                    most = damage;
                }
            }
            return out;
        }

        // 0x09B89468 counts in floats and keeps a byte
        std::vector<int> doses_of(const attacker& weapon, const shot_aim& aim, const int charge, const move_book& book) {
            constexpr int strongest = 255;
            float times = static_cast<float>(book.get("bow.poison", charge));
            times *= weapon.get_coatings().is_poison_improved() ? static_cast<float>(book.get("poison_coating.improved")) : 1;
            times *= weapon.has(threshold_ids::status_up) ? static_cast<float>(book.get("shot.status_up")) : 1;
            const int kind = weapon.get_shots().at(static_cast<std::size_t>(charge)).get_kind();
            const int value = std::min(strongest, static_cast<int>(static_cast<float>(book.get_shots().poison_of(kind)) * times));
            double hits = 0;
            for (const aimed_hits& one : aim.get_hits()) {
                hits += one.get_count();
            }
            // what is left of an average hit is a weaker dose
            constexpr double whole = 1e-6;
            std::vector<int> out(static_cast<std::size_t>(hits + whole), value);
            if (const int rest = static_cast<int>((hits - static_cast<double>(out.size())) * value); rest > 0) {
                out.push_back(rest);
            }
            return out;
        }

        // what the coating adds to the arrows has its own place
        damage_split powered_damage(const damage_split& plain, damage_split powered) {
            const double more = powered.get(damage_source::arrows) - plain.get(damage_source::arrows);
            powered.add(damage_source::arrows, -more);
            powered.add(damage_source::coatings, more);
            return powered;
        }

        std::vector<charged_shot> shots_by_charge(const attacker& weapon, const target& monster, const std::size_t part, const int low, const move_book& book) {
            const std::vector<weapon_move>& moves = book.moves_of(weapon.get_class());
            const double drawn = drained_stamina(weapon, -book.get("stamina.draw"), book);
            std::vector<charged_shot> out;
            for (std::size_t charge = 0; charge < weapon.get_shots().size(); charge++) {
                if (weapon.get_shots().at(charge).is_from_skill() && !weapon.has(threshold_ids::capacity_up)) {
                    continue;
                }
                const int level = static_cast<int>(charge);
                if (reach_of_arrows(weapon, level, book) <= low) {
                    continue;
                }
                const double power = book.get("power_coating.power");
                const shot_aim* aim = aim_of(weapon, monster, part, level, 1, true, book);
                if (aim == nullptr) {
                    continue;
                }
                const shot_aim* poisoning = takes_poison(weapon) ? aim_of(weapon, monster, part, level, 1, false, book) : nullptr;
                const std::string name = level > 0 ? "shot" : "shot_uncharged";
                const double draw = std::max<double>(frames_between(moves, "draw", name), frames_of(weapon, level, book));
                const double pause = frames_between(moves, name, "draw");
                const damage_split plain = damage_of(weapon, monster, *aim, level, 1, true, book);
                out.push_back({level, draw + pause, draw * drawn - pause * book.get("stamina.back"), plain,
                               takes_power(weapon) ? powered_damage(plain, damage_of(weapon, monster, *aim_of(weapon, monster, part, level, power, true, book), level, power, true, book)) : plain,
                               poisoning != nullptr ? damage_of(weapon, monster, *poisoning, level, 1, false, book) : damage_split(),
                               poisoning != nullptr ? doses_of(weapon, *poisoning, level, book) : std::vector<int>()});
            }
            return out;
        }

        // how long the coating takes, Auto-Reload does it at once
        double coating_frames(const attacker& weapon, const move_book& book) {
            constexpr int first_reload_skill = 47;
            constexpr int last_reload_skill = 52;
            if (weapon.has(threshold_ids::auto_reload)) {
                return 0;
            }
            double speed = 1;
            for (int skill = first_reload_skill; skill <= last_reload_skill; skill++) {
                if (weapon.has(skill)) {
                    speed = book.get("bow.coat_speed", skill);
                    break;
                }
            }
            return frames_at_speed(book.moves_of(weapon.get_class()), "coat", "idle", speed);
        }

        // so many poisoned shots of one charge, with the rest they need when the stamina is not enough
        poisoned_start start_with(const charged_shot& one, const int count, const double coating_time, const monster_poison& poison, const move_book& book) {
            const double missing = std::max(0.0, count * one.stamina - book.get("stamina.full"));
            const double of_shot = one.frames + missing / book.get("stamina.back") / count;
            std::vector<poison_dose> doses;
            for (int index = 0; index < count; index++) {
                for (const int value : one.doses) {
                    doses.emplace_back(coating_time + index * of_shot, value);
                }
            }
            damage_split sum;
            sum.add(one.poisoned, count);
            sum.add(damage_source::poison, poison_damage(poison, doses));
            return {coating_time + count * of_shot, count * one.stamina - missing, sum, {fired_shots("Poison Coating", one.charge, count, sum)}};
        }

        // every start that is worth a try, the first one without poison: a shot that begins no new poison only takes the time
        std::vector<poisoned_start> starts_of(const attacker& weapon, const target& monster, const std::vector<charged_shot>& shots, const move_book& book) {
            std::vector<poisoned_start> out(1);
            const std::optional<monster_poison> poison = monster.get_poison_before_rank();
            if (!poison || !takes_poison(weapon)) {
                return out;
            }
            for (const charged_shot& one : shots) {
                double most = 0;
                for (int count = 1; count <= static_cast<int>(book.get("poison_coating.carried")); count++) {
                    poisoned_start start = start_with(one, count, coating_frames(weapon, book), *poison, book);
                    if (start.damage.get(damage_source::poison) > most) {
                        most = start.damage.get(damage_source::poison);
                        out.push_back(std::move(start));
                    }
                }
            }
            return out;
        }

        // the best shares of the shots with so much of the coating, the rest of the time gives the stamina back
        damage_result shot_out(const std::vector<charged_shot>& shots, const poisoned_start& start, const std::size_t part, const double coatings, const double coating_time, const move_book& book) {
            std::vector<double> gains;
            std::vector<std::vector<double>> costs(3);
            const auto choice = [&](const double gain, const double frames, const double stamina, const double coating) {
                gains.push_back(gain);
                costs.at(0).push_back(frames);
                costs.at(1).push_back(stamina);
                costs.at(2).push_back(coating);
            };
            for (const charged_shot& one : shots) {
                choice(one.powered.get_total(), one.frames, one.stamina, 1);
            }
            for (const charged_shot& one : shots) {
                choice(one.plain.get_total(), one.frames, one.stamina, 0);
            }
            choice(0, 1, -book.get("stamina.back"), 0);
            const std::vector<double> shares = best_shares(gains, costs, {fight_frames - start.frames - coating_time, book.get("stamina.full") - start.stamina + coating_time * book.get("stamina.back"), coatings});

            damage_split whole = start.damage;
            std::vector<fired_shots> fired = start.fired;
            for (std::size_t place = 0; place < 2 * shots.size(); place++) {
                if (shares.at(place) <= 0) {
                    continue;
                }
                const bool powered = place < shots.size();
                const charged_shot& one = shots.at(place % shots.size());
                damage_split sum;
                sum.add(powered ? one.powered : one.plain, shares.at(place));
                whole.add(sum);
                fired.emplace_back(powered ? "Power Coating" : "", one.charge, shares.at(place), sum);
            }
            return {whole, {}, part, 0, false, 0, std::move(fired)};
        }
    }

    std::optional<damage_result> bow_shots(const attacker& weapon, const target& monster, const std::size_t part, const move_book& book, const int low) {
        const std::vector<charged_shot> shots = shots_by_charge(weapon, monster, part, low, book);
        if (shots.empty()) {
            return std::nullopt;
        }
        std::optional<damage_result> best;
        const auto better = [&](damage_result other) {
            if (!best || other.get_damage().get_total() > best->get_damage().get_total()) {
                best = std::move(other);
            }
        };
        for (const poisoned_start& start : starts_of(weapon, monster, shots, book)) {
            better(shot_out(shots, start, part, 0, 0, book));
            if (takes_power(weapon)) {
                better(shot_out(shots, start, part, book.get("power_coating.carried"), coating_frames(weapon, book), book));
            }
        }
        return best;
    }
} // user_data
