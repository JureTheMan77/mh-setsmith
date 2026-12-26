#include "gunlance_plan.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

#include "best_cycle.h"
#include "blade_steps.h"
#include "class_plan.h"
#include "threshold_ids.h"

namespace user_data {
    namespace {
        constexpr int yellow = 2;
        constexpr int wyvern_hits = 4; // http://www.mhp2g.com/bbs_weapon/index.cgi?mode=view&no=2011&p=14
        constexpr double units_in_frame = 2;

        int scaled(const int amount, const double times) {
            return static_cast<int>(static_cast<float>(amount) * static_cast<float>(times));
        }

        double skill_of(const attacker& weapon, const move_book& book) {
            return weapon.has(threshold_ids::gunnery_king) ? book.get("artillery_god.shell") : weapon.has(threshold_ids::gunnery_master) ? book.get("artillery.shell") : 1;
        }

        double wear_of(const attacker& weapon, const double full) {
            return std::abs(full) * (weapon.has(threshold_ids::sharp_sword) ? 0.5 : 1);
        }

        int fire_of(const int fire, const target_part& part) {
            return scaled(fire, part.get_element(weapon_attribute::fire) / 100.0);
        }

        int shell_damage(const attacker& weapon, const target_part& part, const int colour, const move_book& book) {
            const double blade = colour < yellow ? book.get("shell.low_sharpness") : 1;
            return scaled(scaled(weapon.get_shells()->get_power(), skill_of(weapon, book)), blade) + fire_of(scaled(weapon.get_shells()->get_fire(), blade), part);
        }

        bool has_hit(const weapon_move& one, const hit_kind kind) {
            return std::ranges::contains(one.get_hits(), kind, &move_hit::get_kind);
        }

        const weapon_move& move_of(const std::vector<weapon_move>& moves, const std::string_view name) {
            const auto found = std::ranges::find(moves, name, &weapon_move::get_name);
            if (found == moves.end()) {
                throw std::runtime_error("The game data has no Wyvern's Fire");
            }
            return *found;
        }

        // the same moves for every number of shells left, a place is the move and as many times all the moves as there are shells
        std::vector<move_edge> loaded_steps(const attacker& weapon, const target_part& part, const int colour, const move_book& book) {
            const std::vector<weapon_move>& moves = book.moves_of(weapon.get_class());
            const int kind = weapon.get_shells()->get_kind();
            const std::size_t most = static_cast<std::size_t>(book.get("shell.loaded", kind)) + (weapon.has(threshold_ids::capacity_up) ? 1 : 0);
            const double wear = wear_of(weapon, book.get("shell.sharpness", kind));
            const int damage = shell_damage(weapon, part, colour, book);
            std::vector<move_edge> out;
            for (const move_edge& step : blade_steps(weapon, part, colour, book)) {
                const weapon_move& one = moves.at(step.get_from());
                if (has_hit(one, hit_kind::wyvern) || has_hit(moves.at(step.get_to()), hit_kind::wyvern)) {
                    continue;
                }
                const bool shoots = has_hit(one, hit_kind::shell);
                damage_split sum = step.get_damage();
                sum.add(damage_source::shells, shoots ? damage : 0);
                for (std::size_t shells = shoots ? 1 : 0; shells <= most; shells++) {
                    const std::size_t left = has_hit(one, hit_kind::reload) ? most : shoots ? shells - 1 : shells;
                    out.emplace_back(step.get_from() + shells * moves.size(), step.get_to() + left * moves.size(), step.get_frames(), sum, step.get_wear() + (shoots ? wear : 0));
                }
            }
            return out;
        }

        // every one of the fight, the first at once and the others when it has cooled down
        chain wyvern_fires(const attacker& weapon, const target_part& part, const move_book& book) {
            const std::vector<weapon_move>& moves = book.moves_of(weapon.get_class());
            const weapon_move& fire = move_of(moves, "wyvern_fire");
            const std::vector<move_next>& guard = move_of(moves, "guard").get_next();
            const auto start = std::ranges::find_if(guard, [&](const move_next& next) { return moves.at(next.get_to()).get_name() == "wyvern_fire"; });
            if (start == guard.end() || fire.get_next().empty()) {
                throw std::runtime_error("The game data has no way into Wyvern's Fire");
            }
            const double frames = (start->get_at() + fire.get_next().front().get_at()) / units_in_frame;
            const double cooldown = book.get(weapon.has(threshold_ids::gunnery_king) ? "wyvern_fire.cooldown_short" : "wyvern_fire.cooldown");
            damage_split damage;
            damage.add(damage_source::shells, wyvern_hits * (scaled(weapon.get_shells()->get_wyvern_power(), skill_of(weapon, book)) + fire_of(weapon.get_shells()->get_wyvern_fire(), part)));
            const chain once({fire.get_label()}, frames, damage, wear_of(weapon, book.get("wyvern_fire.sharpness")), 0, false);
            return once.repeated(std::floor((fight_frames - frames) / cooldown) + 1);
        }
    }

    fight_plan gunlance_plan(const attacker& weapon, const target_part& part, const int colour, const move_book& book, const double frames_of_wear) {
        if (!weapon.get_shells()) {
            throw std::invalid_argument("a gunlance without shells");
        }
        const std::vector<move_edge> steps = loaded_steps(weapon, part, colour, book);
        std::optional<std::vector<std::size_t>> circle = best_cycle(steps, frames_of_wear);
        if (!circle) {
            throw std::runtime_error("The game data has no chain of attacks for a gunlance");
        }
        chain cycle = chain_of(std::move(*circle), steps, book.moves_of(weapon.get_class()));
        chain fires = wyvern_fires(weapon, part, book);
        const bool worth = fires.get_rate(frames_of_wear) > cycle.get_rate(frames_of_wear);
        return fight_plan(std::move(cycle), worth ? std::optional(std::move(fires)) : std::nullopt);
    }
} // user_data
