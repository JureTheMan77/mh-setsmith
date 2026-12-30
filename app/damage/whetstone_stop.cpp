#include "whetstone_stop.h"

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "best_cycle.h"
#include "blade_steps.h"
#include "named_moves.h"
#include "threshold_ids.h"

namespace user_data {
    namespace {
        constexpr std::size_t most_steps = 12; // out of the chain or back, more never pay off
        constexpr double noise = 1e-9;

        // some moves one after another and what they are worth in place of the chain
        struct way {
            chain done;
            double worth;
        };

        using ways = std::vector<std::optional<way>>; // by the place of the move

        class prices {
        private:
            const std::vector<weapon_move>& moves;
            double rate;
            double frames_of_wear;

        public:
            prices(const std::vector<weapon_move>& moves, const double rate, const double frames_of_wear) : moves(moves), rate(rate), frames_of_wear(frames_of_wear) {
            }

            [[nodiscard]] way of(chain one) const {
                const double worth = one.get_damage().get_total() - rate * (one.get_frames() + one.get_wear() * frames_of_wear);
                return {std::move(one), worth};
            }

            [[nodiscard]] std::vector<way> of(const std::vector<move_edge>& steps) const {
                std::vector<way> out;
                for (const move_edge& step : steps) {
                    const std::string& label = moves.at(step.get_from()).get_label();
                    out.push_back(of(chain(label.empty() ? std::vector<std::string>{} : std::vector{label}, step.get_frames(), step.get_damage(), step.get_wear(), 0, false, step.get_hits(), step.get_stun())));
                }
                return out;
            }
        };

        bool keep_better(std::optional<way>& kept, const way& first, const way& second) {
            if (kept && first.worth + second.worth <= kept->worth + noise) {
                return false;
            }
            kept = way(first.done.followed_by(second.done), first.worth + second.worth);
            return true;
        }

        // the best way from every move to one of those already there
        ways ways_to(ways out, const std::vector<move_edge>& steps, const prices& price) {
            const std::vector<way> parts = price.of(steps);
            bool better = true;
            for (std::size_t round = 0; round < most_steps && better; round++) {
                better = false;
                const ways known = out;
                for (std::size_t index = 0; index < steps.size(); index++) {
                    if (const std::optional<way>& rest = known.at(steps.at(index).get_to())) {
                        better |= keep_better(out.at(steps.at(index).get_from()), parts.at(index), *rest);
                    }
                }
            }
            return out;
        }

        // the best way to every move from one of those already there
        ways ways_from(ways out, const std::vector<move_edge>& steps, const prices& price) {
            const std::vector<way> parts = price.of(steps);
            bool better = true;
            for (std::size_t round = 0; round < most_steps && better; round++) {
                better = false;
                const ways known = out;
                for (std::size_t index = 0; index < steps.size(); index++) {
                    if (const std::optional<way>& first = known.at(steps.at(index).get_from())) {
                        better |= keep_better(out.at(steps.at(index).get_to()), *first, parts.at(index));
                    }
                }
            }
            return out;
        }

        // nobody counts here what the shells do, how they wear the blade and how many are left
        std::vector<move_edge> without_shells(const std::vector<move_edge>& steps, const std::vector<weapon_move>& moves) {
            const auto of_shells = [&](const std::size_t place) {
                return std::ranges::any_of(moves.at(place).get_hits(), [](const move_hit& hit) { return hit.get_kind() == hit_kind::shell || hit.get_kind() == hit_kind::reload || hit.get_kind() == hit_kind::wyvern; });
            };
            std::vector<move_edge> out;
            std::ranges::copy_if(steps, std::back_inserter(out), [&](const move_edge& step) { return !of_shells(step.get_from()) && !of_shells(step.get_to()); });
            return out;
        }

        // the moves a whetstone can follow, up to its start
        ways last_moves(const std::vector<weapon_move>& moves, const prices& price) {
            ways out(moves.size());
            for (std::size_t place = 0; place < moves.size(); place++) {
                const weapon_move& one = moves.at(place);
                const auto found = std::ranges::find_if(one.get_next(), [&](const move_next& next) { return moves.at(next.get_to()).get_name() == "sharpen"; });
                if (found != one.get_next().end()) {
                    out.at(place) = price.of(chain(one.get_label().empty() ? std::vector<std::string>{} : std::vector{one.get_label()}, found->get_at() / units_in_frame, {}, 0, 0, false));
                }
            }
            return out;
        }
    }

    whetstone_stop stop_for_whetstone(const step_book& known, const int worn_colour, const int colour, const double rate, const double frames_of_wear) {
        const attacker& weapon = known.get_weapon();
        const std::vector<weapon_move>& moves = known.get_moves();
        // the spirit slashes need a gauge
        const stance how = weapon.get_class() == data_structures::weapon_class::long_sword ? stance::filling : stance::plain;
        const std::vector<move_edge> steps = without_shells(known.of(colour, how), moves);
        const std::optional<std::vector<std::size_t>> circle = best_cycle(steps, frames_of_wear);
        if (!circle) {
            throw std::runtime_error("The game data has no chain of attacks for the weapon");
        }
        const prices price(moves, rate, frames_of_wear);
        const ways out = ways_to(last_moves(moves, price), without_shells(known.of(worn_colour, how), moves), price);
        ways drawn(moves.size());
        for (const move_next& next : move_named(moves, "sharpen").get_next()) {
            drawn.at(next.get_to()) = way(chain({}, 0, {}, 0, 0, false), 0);
        }
        const ways back = ways_from(std::move(drawn), steps, price);

        // the chain is left and taken up again before the same move
        std::optional<std::size_t> best;
        const auto worth_at = [&](const std::size_t place) { return out.at(place)->worth + back.at(place)->worth; };
        for (const std::size_t step : *circle) {
            const std::size_t place = steps.at(step).get_from();
            if (out.at(place) && back.at(place) && (!best || worth_at(place) > worth_at(*best))) {
                best = place;
            }
        }
        if (!best) {
            throw std::runtime_error("The game data has no way to sharpen the weapon");
        }
        const double skipped = weapon.has(threshold_ids::fast_sharpening) ? known.get_book().get("sharpen.skip_to") - known.get_book().get("sharpen.skip_from") : 0;
        return {out.at(*best)->done, frames_between(moves, "sharpen", "draw") - skipped / units_in_frame, back.at(*best)->done};
    }
} // user_data
