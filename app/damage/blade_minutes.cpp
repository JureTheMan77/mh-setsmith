#include "blade_minutes.h"

#include <algorithm>
#include <cstddef>
#include <functional>
#include <limits>
#include <numeric>
#include <optional>
#include <set>
#include <stdexcept>
#include <utility>
#include <vector>

#include "blade_fight.h"
#include "blade_plans.h"
#include "blade_poison.h"
#include "class_plan.h"
#include "poison.h"
#include "song_effects.h"
#include "song_plan.h"

namespace user_data {
    namespace {
        // all but the empty one
        std::vector<std::set<int>> subsets_of(const std::set<int>& all) {
            std::vector<std::set<int>> out;
            for (const int one : all) {
                const std::size_t count = out.size();
                out.push_back({one});
                for (std::size_t place = 0; place < count; place++) {
                    std::set<int> larger = out.at(place);
                    larger.insert(one);
                    out.push_back(std::move(larger));
                }
            }
            return out;
        }

        blade_fight fought(blade_plans& plans, const song_plan& songs, const whetstone_use& use) {
            blade_fight one(plans, songs, use);
            one.run();
            return one;
        }

        // Where the bar can be when sharpening pays the most: just before the end of a colour, so that the last attacks still have it, or
        // where a whetstone fills the bar or a colour to its end. Between two of them more or less of a colour only shifts the average one way.
        std::vector<int> levels_of(const blade_plans& plans) {
            const blade_bar& bar = plans.get_bar();
            std::set<int> ends = {bar.get_length()};
            for (int colour = plans.get_top(); colour > blade_bar::red; colour = bar.next_below(colour)) {
                ends.insert(bar.end_of(colour));
            }
            std::set<int> out = {0};
            for (const int end : ends) {
                out.insert(end + 1);
                out.insert(std::max(end - plans.get_restored(), 0));
            }
            out.erase(out.lower_bound(bar.get_length()), out.end());
            return {out.begin(), out.end()};
        }

        // sharpened at the level and as often as it does the most
        blade_fight fought(blade_plans& plans, const song_plan& songs, const std::vector<int>& levels, const int carried) {
            constexpr int patience = 3; // the end of the fight makes the damage go up and down a little
            blade_fight best = fought(plans, songs, whetstone_use(levels.back(), 0));
            if (plans.get_top() == blade_bar::red) {
                return best;
            }
            for (const int level : levels) {
                blade_fight one = fought(plans, songs, {level, carried});
                // without the last whetstones, which may not pay off before the time is up
                int worse = 0;
                for (int most = one.get_sharpenings() - 1; most > 0 && worse < patience; most--) {
                    blade_fight fewer = fought(plans, songs, {level, most});
                    worse++;
                    if (fewer.get_damage().get_total() > one.get_damage().get_total()) {
                        one = std::move(fewer);
                        worse = 0;
                    }
                }
                if (one.get_damage().get_total() > best.get_damage().get_total()) {
                    best = std::move(one);
                }
            }
            return best;
        }

        // The fight is not endless: sharpened a little earlier the last whetstone may still pay off. Around the best one so far, first in
        // large steps of the bar, then in smaller ones.
        blade_fight refined(blade_plans& plans, const song_plan& songs, blade_fight best, const int carried) {
            constexpr int large = 4;
            const int length = plans.get_bar().get_length();
            const auto attempt = [&](const int level) {
                if (level < 0 || level >= length) {
                    return;
                }
                if (blade_fight one = fought(plans, songs, std::vector{level}, carried); one.get_damage().get_total() > best.get_damage().get_total()) {
                    best = std::move(one);
                }
            };
            for (int level = 0; level < length; level += large) {
                attempt(level);
            }
            for (int step = large / 2; step > 0; step /= 2) {
                const int level = best.get_use().get_level();
                attempt(level - step);
                attempt(level + step);
            }
            return best;
        }

        // the best of all the ways to keep the songs up
        blade_fight best_fight(const attacker& weapon, const move_book& book, blade_plans& plans, const bool exactly) {
            constexpr int no_limit = 100;
            const int carried = static_cast<int>(book.get("whetstone.carried"));
            const std::vector<int> levels = levels_of(plans);
            const song_plan silent(weapon, book, {}, 0, false);
            blade_fight best = fought(plans, silent, levels, carried);
            // the songs hardly change when to sharpen
            const std::vector<int> same = {best.get_use().get_level()};
            std::optional<song_plan> kept_up;
            const auto better = [&](const song_plan& songs) {
                blade_fight other = fought(plans, songs, same, carried);
                const int replays = other.get_songs().get_replays();
                if (other.get_damage().get_total() > best.get_damage().get_total()) {
                    best = std::move(other);
                    kept_up = songs;
                }
                return replays;
            };
            for (const std::set<int>& kept : subsets_of(song_effects(weapon, book))) {
                for (const bool together : {false, true}) {
                    if (together && kept.size() < 2) {
                        continue;
                    }
                    for (int most = better(song_plan(weapon, book, kept, no_limit, together)) - 1; most > 0; most--) {
                        better(song_plan(weapon, book, kept, most, together));
                    }
                }
            }
            const song_plan& songs = kept_up ? *kept_up : silent;
            if (kept_up) {
                best = fought(plans, songs, levels, carried);
            }
            return exactly && plans.get_top() != blade_bar::red ? refined(plans, songs, std::move(best), carried) : best;
        }

        // one part of the monster with the most it could take
        struct open_part {
            std::size_t place;
            blade_plans plans;
            double most;
        };

        // The best chain with every song and never a whetstone. A worse colour can do more, a hit that is not good holds the animation for
        // less. Poison depends on the hits, not on what the part takes.
        double most_of(const attacker& weapon, const target& monster, const move_book& book, blade_plans& plans) {
            if (monster.get_poison() && std::ranges::contains(weapon.get_attributes(), weapon_attribute::poison, &attribute_value::get_kind)) {
                return std::numeric_limits<double>::infinity();
            }
            const std::set<int> songs = song_effects(weapon, book);
            double rate = 0;
            double opening = 0;
            for (int colour = plans.get_top(); colour >= blade_bar::red; colour--) {
                const fight_plan& plan = plans.plan_of(colour, songs, 0);
                rate = std::max(rate, plan.get_cycle().get_rate());
                opening = std::max(opening, plan.get_opening() ? plan.get_opening()->get_damage().get_total() : 0);
            }
            return rate * fight_frames + opening;
        }

        damage_result fight_on(const attacker& weapon, const target& monster, open_part& part, const move_book& book, const bool exactly) {
            const blade_fight fight = best_fight(weapon, book, part.plans, exactly);
            const int top = part.plans.get_top();
            const chain& cycle = part.plans.plan_of(top, song_effects(weapon, book), part.plans.frames_of_wear(top, fight.get_use())).get_cycle();
            damage_split damage = fight.get_damage();
            if (monster.get_poison()) {
                damage.add(damage_source::poison, poison_damage(*monster.get_poison(), blade_doses(weapon, fight.get_hits())));
            }
            return {damage, cycle.get_moves(), part.place, fight.get_sharpenings(), cycle.is_bouncing(), fight.get_songs().get_replays()};
        }
    }

    damage_result blade_minutes(const attacker& weapon, const target& monster, const move_book& book) {
        std::vector<open_part> parts;
        for (std::size_t place = 0; place < monster.get_parts().size(); place++) {
            blade_plans plans(weapon, monster.get_parts().at(place), book);
            const double most = most_of(weapon, monster, book, plans);
            parts.emplace_back(place, std::move(plans), most);
        }
        // the most promising first, most of the others need no fight then
        std::vector<std::size_t> order(parts.size());
        std::iota(order.begin(), order.end(), std::size_t{0});
        std::ranges::stable_sort(order, std::greater(), [&](const std::size_t place) { return parts.at(place).most; });
        std::optional<damage_result> best;
        for (const std::size_t place : order) {
            if (best && parts.at(place).most <= best->get_damage().get_total()) {
                break;
            }
            damage_result found = fight_on(weapon, monster, parts.at(place), book, false);
            if (!best || found.get_damage().get_total() > best->get_damage().get_total()) {
                best = std::move(found);
            }
        }
        if (!best) {
            throw std::invalid_argument("a monster without parts");
        }
        // it does not count the poison, which may lose more than the attacks win
        damage_result exact = fight_on(weapon, monster, parts.at(best->get_part()), book, true);
        return exact.get_damage().get_total() > best->get_damage().get_total() ? exact : *best;
    }
} // user_data
