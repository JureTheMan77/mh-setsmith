#include "blade_plans.h"

#include <algorithm>
#include <stdexcept>

#include "class_plan.h"
#include "song_effects.h"
#include "threshold_ids.h"

namespace user_data {
    namespace {
        constexpr double units_in_frame = 2;

        const weapon_sharpness& blade_of(const attacker& weapon) {
            if (!weapon.get_sharpness()) {
                throw std::invalid_argument("not a blade");
            }
            return *weapon.get_sharpness();
        }

        double frames_of_sharpening(const attacker& weapon, const move_book& book) {
            const double skipped = weapon.has(threshold_ids::fast_sharpening) ? book.get("sharpen.skip_to") - book.get("sharpen.skip_from") : 0;
            return (book.get("sharpen.length") - skipped) / units_in_frame;
        }
    }

    blade_plans::blade_plans(const attacker& weapon, const target_part& part, const move_book& book)
        : weapon(weapon), part(part), book(book), bar(blade_of(weapon)), top(bar.top_colour()), sharpening(frames_of_sharpening(weapon, book)),
          restored(std::min<double>(bar.length_of(top), book.get("sharpen.restored"))) {
    }

    const fight_plan& blade_plans::plan_of(const int colour, const std::set<int>& songs) {
        const auto found = plans.find({colour, songs});
        if (found != plans.end()) {
            return found->second;
        }
        // the best colour pays for its sharpening, red is never sharpened
        const double frames_of_wear = colour == top && top > blade_bar::red ? sharpening / restored : 0;
        const attacker boosted = with_songs(weapon, songs, book);
        fight_plan plan = class_plan(boosted, part, colour, book, frames_of_wear);
        if (!songs.empty()) {
            const auto split = [&](const chain& one) { return one.with_damage(split_songs(one.get_damage(), weapon, boosted)); };
            plan = fight_plan(split(plan.get_cycle()), plan.get_opening().transform(split));
        }
        return plans.emplace(std::pair(colour, songs), std::move(plan)).first->second;
    }

    const recital& blade_plans::recital_of(const int colour, const std::set<int>& songs, const std::set<int>& played) {
        const auto found = recitals.find({colour, songs, played});
        if (found != recitals.end()) {
            return found->second;
        }
        const attacker boosted = with_songs(weapon, songs, book);
        const recital one = play_songs(boosted, part, colour, book, played);
        return recitals.emplace(std::tuple(colour, songs, played), recital(one.get_chain().with_damage(split_songs(one.get_chain().get_damage(), weapon, boosted)), one.get_sounds())).first->second;
    }
} // user_data
