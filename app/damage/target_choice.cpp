#include "target_choice.h"

#include <algorithm>
#include <optional>
#include <utility>

namespace user_data {
    namespace {
        // A part of the resistances is made of spheres that wear down different healths, every one of them is hit as often as the others.
        std::vector<double> shares_of(const target& monster, const std::size_t part, const std::vector<part_break>& breaks) {
            const std::vector<body_sphere>& body = monster.get_aims().get_body();
            const auto here = [&](const body_sphere& one) { return std::cmp_equal(one.get_part(), part); };
            const auto all = static_cast<double>(std::ranges::count_if(body, here));
            std::vector<double> out;
            for (const part_break& one : breaks) {
                const auto its = std::ranges::count_if(body, [&](const body_sphere& sphere) { return here(sphere) && std::cmp_equal(sphere.get_counted(), one.get_part()); });
                out.push_back(body.empty() ? (one.get_part() == part ? 1 : 0) : all > 0 ? static_cast<double>(its) / all : 0);
            }
            return out;
        }
    }

    target_choice::target_choice(const target& monster, std::vector<int> reaches, const bool is_blade, lost_time its_lost) : lost(std::move(its_lost)) {
        std::ranges::sort(reaches);
        // every attack that reaches the part so high also reaches the option, and no other one
        const auto option_at = [&](const std::size_t part, const int low) {
            const auto above = std::ranges::upper_bound(reaches, low);
            const aim_option wanted(part, above == reaches.begin() ? 0 : *std::ranges::prev(above));
            const auto found = std::ranges::find(options, wanted);
            const auto place = static_cast<std::size_t>(found - options.begin());
            if (found == options.end()) {
                options.push_back(wanted);
            }
            return place;
        };
        const auto moment_of = [&](const double share, const auto& low_of) {
            moment out(share, {});
            for (std::size_t part = 0; part < monster.get_parts().size(); part++) {
                const std::optional<int> low = low_of(part);
                if (low && monster.get_aims().can_hit(part) && !reaches.empty() && *low < reaches.back()) {
                    out.open.push_back(option_at(part, *low));
                }
            }
            return out;
        };
        const auto moments_of = [&](const std::vector<body_stance>& stances) {
            std::vector<moment> out;
            for (const body_stance& one : stances) {
                out.push_back(moment_of(one.get_share(), [&](const std::size_t part) { return is_blade && !one.is_near() ? std::nullopt : one.low_of(part); }));
            }
            return out;
        };
        const body_motion& motion = monster.get_motion();
        if (motion.empty()) {
            moments.fill({moment_of(1, [&](const std::size_t part) { return std::optional(monster.get_parts().at(part).get_low()); })});
            return;
        }
        for (std::size_t phase = 0; phase < fight_phase_count; phase++) {
            moments.at(phase) = moments_of(motion.get_stances(static_cast<fight_phase>(phase)));
        }
        for (const part_break& one : motion.get_breaks()) {
            reactions.push_back({one.get_frames() * monster.get_rank().get_damage() / (one.get_health() * monster.get_rank().get_part_health()), moments_of(one.get_stances())});
        }
        for (std::size_t part = 0; part < monster.get_parts().size(); part++) {
            counted.push_back(shares_of(monster, part, motion.get_breaks()));
        }
    }

    double target_choice::kept_at(const fight_phase phase, const std::size_t option) const {
        return 1 - lost.of(phase, options.at(option).part);
    }

    double target_choice::frames_of(const std::size_t part, const std::size_t reaction) const {
        return counted.at(part).at(reaction) * reactions.at(reaction).frames;
    }

    // the damage of a frame with what the reaction it brings closer is worth more than the rest of the fight
    double target_choice::worth_of(const std::size_t option, const std::span<const double> rates, const std::span<const double> to_parts, const outcome& known) const {
        const std::size_t part = options.at(option).part;
        double out = rates[option];
        for (std::size_t one = 0; one < reactions.size(); one++) {
            out += to_parts[option] * frames_of(part, one) * (known.of_reactions.at(one) - known.rate);
        }
        return out;
    }

    std::vector<std::size_t> target_choice::open_in(const fight_phase phase) const {
        std::vector<std::size_t> out;
        for (const moment& now : moments.at(static_cast<std::size_t>(phase))) {
            out.append_range(now.open);
        }
        std::ranges::sort(out);
        out.erase(std::ranges::unique(out).begin(), out.end());
        return out;
    }

    // Howard's algorithm for a renewal process: the best targets for a known rate, then the rate of these targets, until it stays.
    target_choice::outcome target_choice::solved(const fight_phase phase, const std::span<const double> rates, const std::span<const double> to_parts) const {
        constexpr double same = 1e-12;
        outcome out;
        for (const reaction& one : reactions) {
            double sum = 0;
            for (const moment& now : one.moments) {
                double most = 0;
                for (const std::size_t option : now.open) {
                    most = std::max(most, rates[option]);
                }
                sum += now.share * most;
            }
            out.of_reactions.push_back(sum);
        }
        while (true) {
            double damage = 0;
            double frames = 1;
            for (const moment& now : moments.at(static_cast<std::size_t>(phase))) {
                double most = 0;
                std::optional<std::size_t> best;
                for (const std::size_t option : now.open) {
                    if (const double worth = kept_at(phase, option) * worth_of(option, rates, to_parts, out); worth > most) {
                        most = worth;
                        best = option;
                    }
                }
                if (best) {
                    const std::size_t part = options.at(*best).part;
                    const double share = now.share * kept_at(phase, *best);
                    damage += share * rates[*best];
                    for (std::size_t one = 0; one < reactions.size(); one++) {
                        const double lying = share * to_parts[*best] * frames_of(part, one);
                        damage += lying * out.of_reactions.at(one);
                        frames += lying;
                    }
                }
            }
            const double fresh = damage / frames;
            if (fresh <= out.rate * (1 + same)) {
                return out;
            }
            out.rate = fresh;
        }
    }

    chosen_shares target_choice::best(const fight_phase phase, const std::span<const double> rates, const std::span<const double> to_parts) const {
        const outcome known = solved(phase, rates, to_parts);
        std::vector<double> shares(options.size());
        std::vector<double> lying(reactions.size());
        const auto best_in = [&](const moment& now, const auto& worth) {
            std::optional<std::size_t> out;
            for (const std::size_t option : now.open) {
                if (worth(option) > (out ? worth(*out) : 0)) {
                    out = option;
                }
            }
            return out;
        };
        double frames = 1;
        double answers = 0;
        for (const moment& now : moments.at(static_cast<std::size_t>(phase))) {
            if (const auto option = best_in(now, [&](const std::size_t one) { return kept_at(phase, one) * worth_of(one, rates, to_parts, known); })) {
                const std::size_t part = options.at(*option).part;
                const double share = now.share * kept_at(phase, *option);
                shares.at(*option) += share;
                answers += now.share - share;
                for (std::size_t one = 0; one < reactions.size(); one++) {
                    const double more = share * to_parts[*option] * frames_of(part, one);
                    lying.at(one) += more;
                    frames += more;
                }
            }
        }
        for (std::size_t one = 0; one < reactions.size(); one++) {
            for (const moment& now : reactions.at(one).moments) {
                if (const auto option = best_in(now, [&](const std::size_t place) { return rates[place]; })) {
                    shares.at(*option) += lying.at(one) * now.share;
                }
            }
        }
        for (double& one : shares) {
            one /= frames;
        }
        return {known.rate, std::move(shares), answers / frames};
    }
} // user_data
