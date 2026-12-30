#include "blade_search.h"

#include <algorithm>
#include <array>
#include <set>
#include <utility>

#include "blade_rates.h"
#include "class_plan.h"
#include "poison.h"
#include "song_effects.h"

namespace user_data {
    namespace {
        // spare the blade as if every unit of the bar had to be brought back, or not at all
        constexpr std::array thrifts = {1.0, 0.0};

        target_part part_for(const attacker& weapon, const target& monster, const std::size_t part, const int low, const move_book& book) {
            const target_part own = monster.get_parts().at(part).raised_to(low);
            return weapon.get_shells() ? own.with_shells(monster.get_aims().shell_fire_at(part, weapon.get_shells()->get_kind(), book), monster.get_aims().wyvern_fire_at(part, book)) : own;
        }

        option_rates rates_of(const attacker& weapon, const blade_fight& fight) {
            double hits = 0;
            for (const hit_run& one : fight.get_hits()) {
                hits += one.get_hits();
            }
            return blade_rates(weapon, fight.get_damage(), hits, fight.get_stun(), fight_frames);
        }

        // its part of the first poisoning, a later one takes more of them
        double poison_of_hit(const attacker& weapon, const monster_poison& poison) {
            const double dose = blade_rates(weapon, {}, 1, 0, 1).poison.value;
            return poison.get_threshold() > 0 ? dose * poison.get_rate() * poison.get_length() / poison.get_threshold() : 0;
        }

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
    }

    std::optional<monster_poison> poison_of(const attacker& weapon, const target& monster) {
        return std::ranges::contains(weapon.get_attributes(), weapon_attribute::poison, &attribute_value::get_kind) ? monster.get_poison_before_rank() : std::nullopt;
    }

    blade_search::blade_search(const attacker& weapon, const target& monster, const std::size_t part, const move_book& book, const int low, const std::optional<int> carried, const bool for_poison)
        : weapon(weapon), monster(monster), book(book), part(part), carried(carried.value_or(static_cast<int>(book.get("whetstone.carried")))), poison(poison_of(weapon, monster)), for_poison(for_poison),
          plans(weapon, part_for(weapon, monster, part, low, book), book, for_poison && poison ? poison_of_hit(weapon, *poison) : 0) {
    }

    blade_search::outcome blade_search::fought(const song_plan& songs, const whetstone_use& use) {
        blade_fight one(plans, songs, use);
        one.run();
        if (!poison) {
            return {std::move(one), 0};
        }
        const dose_rate doses = rates_of(weapon, one).poison;
        return {std::move(one), for_poison ? even_poison(*poison, doses) : poison_damage(*poison, doses)};
    }

    // Where the bar can be when sharpening pays the most: just before the end of a colour, so that the last attacks still have it, or
    // where a whetstone fills the bar or a colour to its end. Between two of them more or less of a colour only shifts the average one way.
    std::vector<int> blade_search::levels() const {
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

    // each as often as it does the most, or never sharpened
    blade_search::outcome blade_search::best_of(const song_plan& songs, const std::vector<whetstone_use>& uses) {
        constexpr int patience = 3; // the end of the fight makes the damage go up and down a little
        outcome out = fought(songs, {0, 0});
        if (plans.get_top() == blade_bar::red) {
            return out;
        }
        for (const whetstone_use& use : uses) {
            outcome one = fought(songs, use);
            // without the last whetstones, which may not pay off before the time is up
            int worse = 0;
            for (int most = one.fight.get_sharpenings() - 1; most > 0 && worse < patience; most--) {
                outcome fewer = fought(songs, {use.get_level(), most, use.get_thrift()});
                worse++;
                if (fewer.get_total() > one.get_total()) {
                    one = std::move(fewer);
                    worse = 0;
                }
            }
            if (one.get_total() > out.get_total()) {
                out = std::move(one);
            }
        }
        return out;
    }

    void blade_search::search() {
        constexpr int no_limit = 100;
        std::vector<whetstone_use> uses;
        for (const int level : levels()) {
            for (const double thrift : thrifts) {
                uses.emplace_back(level, carried, thrift);
            }
        }
        best_songs = song_plan(weapon, book, {}, 0, false);
        best = best_of(*best_songs, uses);
        // the songs hardly change when to sharpen
        const std::vector same = {whetstone_use(best->fight.get_use().get_level(), carried, best->fight.get_use().get_thrift())};
        const auto better = [&](const song_plan& songs) {
            outcome other = best_of(songs, same);
            const int replays = other.fight.get_songs().get_replays();
            if (other.get_total() > best->get_total()) {
                best = std::move(other);
                best_songs = songs;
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
    }

    // The fight is not endless: sharpened a little earlier the last whetstone may still pay off. Around the best one so far, first in
    // large steps of the bar, then in smaller ones.
    void blade_search::refine() {
        constexpr int large = 4;
        const int length = plans.get_bar().get_length();
        const auto attempt = [&](const int level, const double thrift) {
            if (level < 0 || level >= length) {
                return;
            }
            if (outcome one = best_of(*best_songs, {{level, carried, thrift}}); one.get_total() > best->get_total()) {
                best = std::move(one);
            }
        };
        for (const double thrift : thrifts) {
            for (int level = 0; level < length; level += large) {
                attempt(level, thrift);
            }
        }
        // a few levels next to each other can do the same and the best one is past the last of them
        const whetstone_use rough = best->fight.get_use();
        for (int level = rough.get_level() - 2 * large; level <= rough.get_level() + 2 * large; level += large / 2) {
            for (const double thrift : {rough.get_thrift(), 0.25, 0.5}) {
                attempt(level, thrift);
            }
        }
        for (int step = large / 2; step > 0; step /= 2) {
            const whetstone_use use = best->fight.get_use();
            attempt(use.get_level() - step, use.get_thrift());
            attempt(use.get_level() + step, use.get_thrift());
        }
    }

    // The best chain with every song and never a whetstone. A worse colour can do more, a hit that is not good holds the animation for
    // less. The best of the hits and of the stun can come from another colour.
    option_rates blade_search::most() {
        const std::set<int> songs = song_effects(weapon, book);
        option_rates out;
        double opening = 0;
        double opening_of_other = 0;
        double hits = 0;
        double stun = 0;
        for (int colour = plans.get_top(); colour >= blade_bar::red; colour--) {
            const fight_plan& plan = plans.plan_of(colour, songs, 0);
            const chain& cycle = plan.get_cycle();
            const chain& start = plan.get_opening() ? *plan.get_opening() : cycle;
            if (cycle.get_rate() > out.get_damage()) {
                out.raw = cycle.get_damage().get_raw() / cycle.get_frames();
                out.other = cycle.get_damage().get_other() / cycle.get_frames();
            }
            if (plan.get_opening() && start.get_damage().get_total() > opening) {
                opening = start.get_damage().get_total();
                opening_of_other = start.get_damage().get_other();
            }
            hits = std::max({hits, cycle.get_hits() / cycle.get_frames(), start.get_hits() / start.get_frames()});
            stun = std::max({stun, cycle.get_stun() / cycle.get_frames(), start.get_stun() / start.get_frames()});
        }
        damage_split whole;
        whole.add(damage_source::attack, out.raw * fight_frames + opening - opening_of_other);
        whole.add_other(damage_source::element, out.other * fight_frames + opening_of_other);
        return blade_rates(weapon, whole, hits * fight_frames, stun * fight_frames, fight_frames);
    }

    damage_result blade_search::found() {
        if (!best) {
            search();
        }
        const blade_fight& fight = best->fight;
        const int top = plans.get_top();
        const chain& cycle = plans.plan_of(top, song_effects(weapon, book), plans.frames_of_wear(top, fight.get_use())).get_cycle();
        return {fight.get_damage(), cycle.get_moves(), part, fight.get_sharpenings(), cycle.is_bouncing(), fight.get_songs().get_replays()};
    }

    option_rates blade_search::get_rates() const {
        return rates_of(weapon, best->fight);
    }

    damage_result blade_search::found_exactly() {
        if (!best) {
            search();
        }
        if (plans.get_top() != blade_bar::red) {
            refine();
        }
        return found();
    }
} // user_data
