//
// The monster the damage is counted against.
//

#ifndef MHFU_APP_TARGET_H
#define MHFU_APP_TARGET_H

#include <algorithm>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "aim_book.h"
#include "body_sphere.h"
#include "monster_poison.h"
#include "rank_effect.h"
#include "target_part.h"

namespace user_data {
    class target {
    private:
        //// these fields cannot be changed
        std::string name;
        std::vector<target_part> parts;
        std::optional<monster_poison> poison;
        int icon;
        std::shared_ptr<const aim_book> aims; // the copies share it
        std::vector<rank_effect> ranks;
        rank_effect chosen;
        ////

    public:
        // at least one part, no poison when nothing poisons it, without a body every shot hits as often as it can, the ranks from low to G; the highest one counts
        target(std::string name, std::vector<target_part> its_parts, const std::optional<monster_poison>& poison, const int icon = 0, std::vector<body_sphere> body = {}, std::vector<rank_effect> its_ranks = {})
            : name(std::move(name)), parts(std::move(its_parts)), poison(poison), icon(icon), aims(std::make_shared<const aim_book>(std::move(body), parts)), ranks(std::move(its_ranks)),
              chosen(ranks.empty() ? rank_effect(hunt_rank::g, 1, 1, std::make_shared<const body_motion>()) : ranks.back()) {
        }

        // lets every attack through, no element does anything to it
        [[nodiscard]] static target none() {
            return {"", {target_part(100, 100, 100, 0, 0, 0, 0, 0)}, std::nullopt};
        }

        // empty without a monster
        [[nodiscard]] const std::string& get_name() const {
            return name;
        }

        [[nodiscard]] const std::vector<target_part>& get_parts() const {
            return parts;
        }

        [[nodiscard]] const std::optional<monster_poison>& get_poison() const {
            return poison;
        }

        // The rank takes its part of the hits, not of the poison. Among damage that waits for the rank a tick is worth more.
        [[nodiscard]] std::optional<monster_poison> get_poison_before_rank() const {
            return poison.transform([&](const monster_poison& one) { return one.stronger(1 / chosen.get_damage()); });
        }

        // MONSTER.ICON
        [[nodiscard]] int get_icon() const {
            return icon;
        }

        // the same monster in a quest of the rank, or of the closest one above, else below
        [[nodiscard]] target in_rank(const hunt_rank rank) const {
            target out = *this;
            if (!ranks.empty()) {
                const auto found = std::ranges::lower_bound(ranks, rank, {}, &rank_effect::get_rank);
                out.chosen = found != ranks.end() ? *found : ranks.back();
            }
            return out;
        }

        // the ones it is hunted in
        [[nodiscard]] const std::vector<rank_effect>& get_ranks() const {
            return ranks;
        }

        [[nodiscard]] const rank_effect& get_rank() const {
            return chosen;
        }

        [[nodiscard]] const body_motion& get_motion() const {
            return chosen.get_motion();
        }

        // where shots hit it
        [[nodiscard]] const aim_book& get_aims() const {
            return *aims;
        }
    };
} // user_data

#endif //MHFU_APP_TARGET_H
