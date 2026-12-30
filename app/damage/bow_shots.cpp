#include "bow_shots.h"

#include <algorithm>
#include <cstddef>
#include <functional>
#include <optional>
#include <ranges>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "best_shares.h"
#include "named_moves.h"
#include "search_session/weapon_words.h"
#include "shot_damage.h"
#include "shot_reach.h"
#include "stamina.h"
#include "threshold_ids.h"

namespace user_data {
    namespace {
        struct status_coating {
            coating_kind coating;
            int threshold; // the skill that lets every bow take it
            std::optional<status_kind> kind; // poison without one
            std::string values; // of the game
        };

        const std::vector<status_coating>& status_coatings() {
            static const std::vector<status_coating> out = {{coating_kind::poison, threshold_ids::poison_coating, std::nullopt, "poison"},
                                                            {coating_kind::paralysis, threshold_ids::paralysis_coating, status_kind::paralysis, "paralysis"},
                                                            {coating_kind::sleep, threshold_ids::sleep_coating, status_kind::sleep, "sleep"}};
            return out;
        }

        bool takes(const attacker& weapon, const coating_kind coating, const int threshold) {
            return weapon.get_coatings().has(coating) || weapon.has(threshold);
        }

        bool takes_power(const attacker& weapon) {
            return takes(weapon, coating_kind::power, threshold_ids::power_coating);
        }

        bool takes_close(const attacker& weapon) {
            return weapon.uses_close_coating() && takes(weapon, coating_kind::close_range, threshold_ids::close_coating);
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
            damage_split close; // with Close Range Coating
            damage_split first; // of the plain one, a single hit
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
        const shot_aim* aim_of(const attacker& weapon, const target& monster, const std::size_t part, const int charge, const double coating, const bool with_element, const move_book& book, const bool close_range = false) {
            const shot_aim* out = nullptr;
            double most = 0;
            for (const shot_aim& one : monster.get_aims().arrows_at(part, weapon.get_shots().at(static_cast<std::size_t>(charge)).get_kind(), charge, book, close_range, weapon.get_deviation())) {
                if (const double damage = damage_of(weapon, monster, one, charge, coating, with_element, book).get_total(); out == nullptr || damage > most) {
                    out = &one;
                    most = damage;
                }
            }
            return out;
        }

        // of all the arrows that hit; 0x09B89468 counts in floats and keeps a byte
        double dose_of(const attacker& weapon, const status_coating& coating, const shot_aim& aim, const int charge, const move_book& book) {
            constexpr int strongest = 255;
            float times = static_cast<float>(book.get("bow." + coating.values, charge));
            times *= weapon.get_coatings().improves(coating.coating) ? static_cast<float>(book.get(coating.values + "_coating.improved")) : 1;
            times *= weapon.has(threshold_ids::status_up) ? static_cast<float>(book.get("shot.status_up")) : 1;
            const int kind = weapon.get_shots().at(static_cast<std::size_t>(charge)).get_kind();
            const int value = std::min(strongest, static_cast<int>(static_cast<float>(book.get_shots().status_of(kind)) * times));
            return value * std::ranges::fold_left(aim.get_hits() | std::views::transform(&aimed_hits::get_count), 0.0, std::plus{});
        }

        // what the coating adds to the arrows has its own place
        damage_split with_coating(const damage_split& plain, damage_split powered) {
            const double more = powered.get(damage_source::arrows) - plain.get(damage_source::arrows);
            powered.add(damage_source::arrows, -more);
            powered.add(damage_source::coatings, more);
            return powered;
        }

        // with the pause before the next one
        double frames_of_shot(const attacker& weapon, const int level, const move_book& book) {
            const std::vector<weapon_move>& moves = book.moves_of(weapon.get_class());
            const std::string name = level > 0 ? "shot" : "shot_uncharged";
            return std::max<double>(frames_between(moves, "draw", name), frames_of(weapon, level, book)) + frames_between(moves, name, "draw");
        }

        // below 0 when it gives some back
        double stamina_of_shot(const attacker& weapon, const int level, const move_book& book) {
            const double pause = frames_between(book.moves_of(weapon.get_class()), level > 0 ? "shot" : "shot_uncharged", "draw");
            return (frames_of_shot(weapon, level, book) - pause) * drained_stamina(weapon, -book.get("stamina.draw"), book) - pause * book.get("stamina.back");
        }

        bool can_shoot(const attacker& weapon, const std::size_t charge, const int low, const move_book& book) {
            return (!weapon.get_shots().at(charge).is_from_skill() || weapon.has(threshold_ids::capacity_up)) && reach_of_arrows(weapon, static_cast<int>(charge), book) > low;
        }

        std::vector<charged_shot> shots_by_charge(const attacker& weapon, const target& monster, const std::size_t part, const int low, const move_book& book) {
            std::vector<charged_shot> out;
            for (std::size_t charge = 0; charge < weapon.get_shots().size(); charge++) {
                const int level = static_cast<int>(charge);
                const shot_aim* aim = can_shoot(weapon, charge, low, book) ? aim_of(weapon, monster, part, level, 1, true, book) : nullptr;
                if (aim == nullptr) {
                    continue;
                }
                const damage_split plain = damage_of(weapon, monster, *aim, level, 1, true, book);
                charged_shot one = {level, frames_of_shot(weapon, level, book), stamina_of_shot(weapon, level, book), plain, plain, plain, {}};
                if (takes_power(weapon)) {
                    const double power = book.get("power_coating.power");
                    one.powered = with_coating(plain, damage_of(weapon, monster, *aim_of(weapon, monster, part, level, power, true, book), level, power, true, book));
                }
                if (takes_close(weapon)) {
                    one.close = with_coating(plain, damage_of(weapon, monster, *aim_of(weapon, monster, part, level, 1, true, book, true), level, 1, true, book));
                }
                const aimed_hits& hit = aim->get_hits().front();
                one.first = damage_of(weapon, monster, shot_aim({aimed_hits(hit.get_arrow(), hit.get_part(), hit.get_power(), std::min(hit.get_count(), 1.0))}), level, 1, true, book);
                out.push_back(std::move(one));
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

        // so many shots with each coating at most
        struct coated {
            double power = 0;
            double close = 0;
            double frames = 0; // to put them on
        };

        // the best shares of the shots in that time, the rest of it gives the stamina back
        damage_result shot_out(const std::vector<charged_shot>& shots, const std::size_t part, const coated& coatings, const double time, const move_book& book) {
            struct choice {
                const charged_shot* shot;
                std::string name;
                const damage_split* damage;
            };
            std::vector<choice> choices;
            std::vector<double> gains;
            std::vector<std::vector<double>> costs(4);
            const auto cost = [&](const double gain, const double frames, const double stamina, const double power, const double close) {
                gains.push_back(gain);
                costs.at(0).push_back(frames);
                costs.at(1).push_back(stamina);
                costs.at(2).push_back(power);
                costs.at(3).push_back(close);
            };
            const auto choose = [&](const std::string& name, const auto damage, const double power, const double close) {
                for (const charged_shot& one : shots) {
                    choices.push_back({&one, name, &(one.*damage)});
                    cost(choices.back().damage->get_total(), one.frames, one.stamina, power, close);
                }
            };
            if (coatings.power > 0) {
                choose(coated_shots(coating_kind::power), &charged_shot::powered, 1, 0);
            }
            if (coatings.close > 0) {
                choose(coated_shots(coating_kind::close_range), &charged_shot::close, 0, 1);
            }
            choose("", &charged_shot::plain, 0, 0);
            cost(0, 1, -book.get("stamina.back"), 0, 0);
            const std::vector<double> shares = best_shares(gains, costs, {time - coatings.frames, book.get("stamina.full") + coatings.frames * book.get("stamina.back"), coatings.power, coatings.close});

            damage_split whole;
            std::vector<fired_shots> fired;
            for (std::size_t place = 0; place < choices.size(); place++) {
                if (shares.at(place) <= 0) {
                    continue;
                }
                damage_split sum;
                sum.add(*choices.at(place).damage, shares.at(place));
                whole.add(sum);
                fired.emplace_back(choices.at(place).name, choices.at(place).shot->charge, shares.at(place), sum);
            }
            return {whole, {}, part, 0, false, 0, std::move(fired), 0, time};
        }

        std::optional<damage_result> best_shots(const attacker& weapon, const std::vector<charged_shot>& shots, const std::size_t part, const double time, const move_book& book) {
            std::optional<damage_result> best;
            const double once = coating_frames(weapon, book);
            for (const bool power : {false, true}) {
                for (const bool close : {false, true}) {
                    const coated coatings = {power ? book.get("power_coating.carried") : 0, close ? book.get("close_range_coating.carried") : 0, once * ((power ? 1 : 0) + (close ? 1 : 0))};
                    if (shots.empty() || (power && !takes_power(weapon)) || (close && !takes_close(weapon)) || coatings.frames >= time) {
                        continue;
                    }
                    if (damage_result other = shot_out(shots, part, coatings, time, book); !best || other.get_damage().get_total() > best->get_damage().get_total()) {
                        best = std::move(other);
                    }
                }
            }
            return best;
        }

        // the shots of one charge with a status, their stamina comes back before the next one
        void add_load(shooter& out, const status_coating& coating, const int level, const attacker& weapon, const target& monster, const std::vector<aim_option>& options, const move_book& book) {
            load_shot shot = {coated_shots(coating.coating), level, frames_of_shot(weapon, level, book) + std::max(stamina_of_shot(weapon, level, book), 0.0) / book.get("stamina.back"), {}};
            std::vector<double> doses;
            for (const aim_option& one : options) {
                // the coating takes the place of the element
                const shot_aim* aim = can_shoot(weapon, static_cast<std::size_t>(level), one.low, book) ? aim_of(weapon, monster, one.part, level, 1, false, book) : nullptr;
                shot.damage.push_back(aim != nullptr ? damage_of(weapon, monster, *aim, level, 1, false, book) : damage_split());
                doses.push_back(aim != nullptr ? dose_of(weapon, coating, *aim, level, book) : 0);
            }
            out.stock.loads.push_back(load_of(coating.kind, out.stock.supplies.size() - 1, coating_frames(weapon, book), shot, doses));
            out.loads.push_back(std::move(shot));
        }
    }

    shooter bow_shots(const attacker& weapon, const target& monster, const std::vector<aim_option>& options, const move_book& book) {
        shooter out;
        std::vector<std::vector<charged_shot>> shots;
        for (const aim_option& one : options) {
            shots.push_back(shots_by_charge(weapon, monster, one.part, one.low, book));
            std::vector<strong_hit>& strong = out.strong.emplace_back();
            for (const charged_shot& shot : shots.back()) {
                strong.push_back(strong_shot(shot.first, shot.plain, shot.frames));
            }
        }
        for (const status_coating& coating : status_coatings()) {
            if (!takes(weapon, coating.coating, coating.threshold) || !minds(monster, coating.kind)) {
                continue;
            }
            out.stock.supplies.push_back(static_cast<int>(book.get(coating.values + "_coating.carried")));
            for (std::size_t charge = 0; charge < weapon.get_shots().size(); charge++) {
                add_load(out, coating, static_cast<int>(charge), weapon, monster, options, book);
            }
        }
        out.usual = [&weapon, &options, &book, shots = std::move(shots)](const std::size_t option, const double frames, const std::set<std::string>&) { return best_shots(weapon, shots.at(option), options.at(option).part, frames, book); };
        return out;
    }
} // user_data
