#include "blade_plans.h"

#include <algorithm>
#include <stdexcept>
#include <tuple>
#include <utility>

#include "blade_wear.h"
#include "class_plan.h"
#include "song_effects.h"
#include "threshold_ids.h"

namespace user_data {
    namespace {
        const weapon_sharpness& blade_of(const attacker& weapon) {
            if (!weapon.get_sharpness()) {
                throw std::invalid_argument("not a blade");
            }
            return *weapon.get_sharpness();
        }
    }

    blade_plans::blade_plans(const attacker& weapon, const target_part& part, const move_book& book)
        : weapon(weapon), part(part), book(book), bar(blade_of(weapon)), top(bar.top_colour()), restored(restored_by_whetstone(weapon, book)) {
    }

    const step_book& blade_plans::steps_with(const std::set<int>& songs) {
        const auto found = steps.find(songs);
        return found != steps.end() ? found->second : steps.emplace(std::piecewise_construct, std::forward_as_tuple(songs), std::forward_as_tuple(with_songs(weapon, songs, book), part, book)).first->second;
    }

    const fight_plan& blade_plans::plan_of(const int colour, const std::set<int>& songs, const double frames_of_wear) {
        const auto found = plans.find({colour, songs, frames_of_wear});
        if (found != plans.end()) {
            return found->second;
        }
        const step_book& known = steps_with(songs);
        fight_plan plan = class_plan(known, colour, frames_of_wear);
        if (!songs.empty()) {
            const auto split = [&](const chain& one) { return one.with_damage(split_songs(one.get_damage(), weapon, known.get_weapon())); };
            plan = fight_plan(split(plan.get_cycle()), plan.get_opening().transform(split));
        }
        return plans.emplace(std::tuple(colour, songs, frames_of_wear), std::move(plan)).first->second;
    }

    double blade_plans::frames_of_wear(const int colour, const whetstone_use& use) {
        if (use.get_most() == 0 || top == blade_bar::red || bar.end_of(colour) + bar.length_of(colour) <= use.get_level()) {
            return 0;
        }
        if (!lost) {
            lost = std::max(stop_of(top, top, {}).lost_frames(plan_of(top, {}, 0).get_cycle().get_rate()), 0.0);
        }
        // in tens, so that levels close to each other share their plans
        constexpr int about = 10;
        const int units = std::min(bar.get_length() - use.get_level(), restored);
        return use.get_thrift() * *lost / (about * ((units + about - 1) / about));
    }

    const whetstone_stop& blade_plans::stop_of(const int worn_colour, const int colour, const std::set<int>& songs) {
        const auto found = stops.find({worn_colour, colour, songs});
        if (found != stops.end()) {
            return found->second;
        }
        const step_book& known = steps_with(songs);
        const whetstone_stop one = stop_for_whetstone(known, worn_colour, colour, plan_of(colour, songs, 0).get_cycle().get_rate());
        const auto split = [&](const chain& half) { return half.with_damage(split_songs(half.get_damage(), weapon, known.get_weapon())); };
        return stops.emplace(std::tuple(worn_colour, colour, songs), whetstone_stop(split(one.get_before()), one.get_frames(), split(one.get_after()))).first->second;
    }

    const recital& blade_plans::recital_of(const int colour, const std::set<int>& songs, const std::set<int>& played) {
        const auto found = recitals.find({colour, songs, played});
        if (found != recitals.end()) {
            return found->second;
        }
        const step_book& known = steps_with(songs);
        const recital one = play_songs(known, colour, played);
        return recitals.emplace(std::tuple(colour, songs, played), recital(one.get_chain().with_damage(split_songs(one.get_chain().get_damage(), weapon, known.get_weapon())), one.get_sounds())).first->second;
    }
} // user_data
