#include "five_minutes.h"

#include <cstddef>
#include <optional>
#include <set>
#include <stdexcept>
#include <utility>
#include <vector>

#include "blade_fight.h"
#include "blade_plans.h"
#include "blade_poison.h"
#include "bow_shots.h"
#include "bowgun_shots.h"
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

        blade_fight fought(blade_plans& plans, const song_plan& songs) {
            blade_fight one(plans, songs);
            one.run();
            return one;
        }

        // the best of all the ways to keep the songs up
        blade_fight best_fight(const attacker& weapon, const move_book& book, blade_plans& plans) {
            constexpr int no_limit = 100;
            blade_fight best = fought(plans, song_plan(weapon, book, {}, 0, false));
            const auto better = [&](blade_fight other) {
                const int replays = other.get_songs().get_replays();
                if (other.get_damage().get_total() > best.get_damage().get_total()) {
                    best = std::move(other);
                }
                return replays;
            };
            for (const std::set<int>& kept : subsets_of(song_effects(weapon, book))) {
                for (const bool together : {false, true}) {
                    if (together && kept.size() < 2) {
                        continue;
                    }
                    for (int most = better(fought(plans, song_plan(weapon, book, kept, no_limit, together))) - 1; most > 0; most--) {
                        better(fought(plans, song_plan(weapon, book, kept, most, together)));
                    }
                }
            }
            return best;
        }
    }

    namespace {
        // on one part of the monster
        damage_result fight_on(const attacker& weapon, const target& monster, const std::size_t part, const move_book& book) {
            if (weapon.get_class() == data_structures::weapon_class::bow) {
                return bow_shots(weapon, monster, part, book);
            }
            if (data_structures::is_bowgun(weapon.get_class())) {
                return bowgun_shots(weapon, monster, part, book);
            }
            blade_plans plans(weapon, monster.get_parts().at(part), book);
            const blade_fight fight = best_fight(weapon, book, plans);
            const chain& cycle = plans.plan_of(plans.get_top(), song_effects(weapon, book)).get_cycle();
            damage_split damage = fight.get_damage();
            if (monster.get_poison()) {
                damage.add(damage_source::poison, poison_damage(*monster.get_poison(), blade_doses(weapon, fight.get_hits())));
            }
            return {damage, cycle.get_moves(), part, fight.get_sharpenings(), cycle.is_bouncing(), fight.get_songs().get_replays()};
        }
    }

    damage_result five_minutes(const attacker& weapon, const target& monster, const move_book& book) {
        std::optional<damage_result> best;
        for (std::size_t index = 0; index < monster.get_parts().size(); index++) {
            damage_result one = fight_on(weapon, monster, index, book);
            if (!best || one.get_damage().get_total() > best->get_damage().get_total()) {
                best = std::move(one);
            }
        }
        if (!best) {
            throw std::invalid_argument("a monster without parts");
        }
        return *best;
    }
} // user_data
