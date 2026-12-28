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
#include "blade_wear.h"
#include "class_plan.h"
#include "named_moves.h"
#include "threshold_ids.h"

namespace user_data {
    namespace {
        constexpr int yellow = 2;

        int scaled(const int amount, const double times) {
            return static_cast<int>(static_cast<float>(amount) * static_cast<float>(times));
        }

        double skill_of(const attacker& weapon, const move_book& book) {
            return weapon.has(threshold_ids::gunnery_king) ? book.get("artillery_god.shell") : weapon.has(threshold_ids::gunnery_master) ? book.get("artillery.shell") : 1;
        }

        // 0x09C3FE60 counts the low half of the byte down, a new hit each time
        int wyvern_hits(const move_book& book) {
            return 1 + static_cast<int>(book.get("wyvern_fire.again")) % 16;
        }

        damage_split shell_damage(const attacker& weapon, const target_part& part, const int colour, const move_book& book) {
            const double blade = colour < yellow ? book.get("shell.low_sharpness") : 1;
            damage_split out;
            out.add(damage_source::shells, scaled(scaled(weapon.get_shells()->get_power(), skill_of(weapon, book)), blade));
            out.add_other(damage_source::shells, scaled(scaled(weapon.get_shells()->get_fire(), blade), part.get_shell_fire() / 100.0));
            return out;
        }

        bool has_hit(const weapon_move& one, const hit_kind kind) {
            return std::ranges::contains(one.get_hits(), kind, &move_hit::get_kind);
        }

        // the same moves for every number of shells left, a place is the move and as many times all the moves as there are shells
        std::vector<move_edge> loaded_steps(const step_book& known, const int colour) {
            const attacker& weapon = known.get_weapon();
            const move_book& book = known.get_book();
            const std::vector<weapon_move>& moves = known.get_moves();
            const int kind = weapon.get_shells()->get_kind();
            const std::size_t most = static_cast<std::size_t>(book.get("shell.loaded", kind)) + (weapon.has(threshold_ids::capacity_up) ? 1 : 0);
            const double wear = worn(weapon, static_cast<int>(std::abs(book.get("shell.sharpness", kind))));
            const damage_split fired = shell_damage(weapon, known.get_part(), colour, book);
            std::vector<move_edge> out;
            for (const move_edge& step : known.of(colour)) {
                const weapon_move& one = moves.at(step.get_from());
                if (has_hit(one, hit_kind::wyvern) || has_hit(moves.at(step.get_to()), hit_kind::wyvern)) {
                    continue;
                }
                const bool shoots = has_hit(one, hit_kind::shell);
                damage_split sum = step.get_damage();
                if (shoots) {
                    sum.add(fired);
                }
                for (std::size_t shells = shoots ? 1 : 0; shells <= most; shells++) {
                    const std::size_t left = has_hit(one, hit_kind::reload) ? most : shoots ? shells - 1 : shells;
                    out.emplace_back(step.get_from() + shells * moves.size(), step.get_to() + left * moves.size(), step.get_frames(), sum, step.get_wear() + (shoots ? wear : 0), 0, step.get_hits(), step.get_stun());
                }
            }
            return out;
        }

        // every one of the fight, the first at once and the others when it has cooled down
        chain wyvern_fires(const attacker& weapon, const target_part& part, const move_book& book) {
            const std::vector<weapon_move>& moves = book.moves_of(weapon.get_class());
            const weapon_move& fire = move_named(moves, "wyvern_fire");
            const std::vector<move_next>& guard = move_named(moves, "guard").get_next();
            const auto start = std::ranges::find_if(guard, [&](const move_next& next) { return moves.at(next.get_to()).get_name() == "wyvern_fire"; });
            if (start == guard.end() || fire.get_next().empty()) {
                throw std::runtime_error("The game data has no way into Wyvern's Fire");
            }
            const double frames = (start->get_at() + fire.get_next().front().get_at()) / units_in_frame;
            const double cooldown = book.get(weapon.has(threshold_ids::gunnery_king) ? "wyvern_fire.cooldown_short" : "wyvern_fire.cooldown");
            damage_split damage;
            damage.add(damage_source::shells, wyvern_hits(book) * scaled(weapon.get_shells()->get_wyvern_power(), skill_of(weapon, book)));
            damage.add_other(damage_source::shells, wyvern_hits(book) * scaled(weapon.get_shells()->get_wyvern_fire(), part.get_wyvern_fire() / 100.0));
            const chain once({fire.get_label()}, frames, damage, worn(weapon, static_cast<int>(std::abs(book.get("wyvern_fire.sharpness")))), 0, false);
            return once.repeated(std::floor((fight_frames - frames) / cooldown) + 1);
        }
    }

    fight_plan gunlance_plan(const step_book& known, const int colour, const double frames_of_wear) {
        const attacker& weapon = known.get_weapon();
        if (!weapon.get_shells()) {
            throw std::invalid_argument("a gunlance without shells");
        }
        const std::vector<move_edge> steps = loaded_steps(known, colour);
        std::optional<std::vector<std::size_t>> circle = best_cycle(steps, frames_of_wear);
        if (!circle) {
            throw std::runtime_error("The game data has no chain of attacks for a gunlance");
        }
        chain cycle = chain_of(std::move(*circle), steps, known.get_moves());
        chain fires = wyvern_fires(weapon, known.get_part(), known.get_book());
        const bool worth = fires.get_rate(frames_of_wear) > cycle.get_rate(frames_of_wear);
        return fight_plan(std::move(cycle), worth ? std::optional(std::move(fires)) : std::nullopt);
    }
} // user_data
