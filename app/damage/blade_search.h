//
// Looks for the best fight of a blade against one part of the monster: when to sharpen, how often, how much to spare the blade and which
// songs to keep up.
//

#ifndef MHFU_APP_BLADE_SEARCH_H
#define MHFU_APP_BLADE_SEARCH_H

#include <cstddef>
#include <optional>
#include <vector>

#include "attacker.h"
#include "blade_fight.h"
#include "blade_plans.h"
#include "damage_result.h"
#include "monster_poison.h"
#include "move_book.h"
#include "option_rates.h"
#include "song_plan.h"
#include "target.h"
#include "whetstone_use.h"

namespace user_data {
    // before the rank takes its part, nothing when the weapon has none or the monster does not mind
    [[nodiscard]] std::optional<monster_poison> poison_of(const attacker& weapon, const target& monster);

    class blade_search {
    private:
        // a fight with the damage of its poison
        struct outcome {
            blade_fight fight;
            double poison;

            [[nodiscard]] double get_total() const {
                return fight.get_damage().get_total() + poison;
            }
        };

        //// these fields cannot be changed
        const attacker& weapon; // all three outlive this
        const target& monster;
        const move_book& book;
        std::size_t part;
        int carried; // whetstones
        std::optional<monster_poison> poison; // when the weapon has some
        bool for_poison;
        ////
        blade_plans plans;
        std::optional<outcome> best;
        std::optional<song_plan> best_songs;

        [[nodiscard]] outcome fought(const song_plan& songs, const whetstone_use& use);
        [[nodiscard]] std::vector<int> levels() const;
        [[nodiscard]] outcome best_of(const song_plan& songs, const std::vector<whetstone_use>& uses);
        void search();
        void refine();

    public:
        // Low is how high above the ground the part begins, carried are the whetstones, all the hunter can have when nobody says. The
        // chains are chosen by their damage, or by that and their poison.
        blade_search(const attacker& weapon, const target& monster, std::size_t part, const move_book& book, int low = 0, std::optional<int> carried = std::nullopt, bool for_poison = false);

        // the fights point to the plans
        blade_search(const blade_search&) = delete;
        blade_search& operator=(const blade_search&) = delete;

        // no fight on the part does more
        [[nodiscard]] option_rates most();

        // With all the ways to keep the songs up, but only the likely times to sharpen. The poison counts when it looks for the fight, but is not in it.
        [[nodiscard]] damage_result found();

        // of the fight that found() or found_exactly() gave last
        [[nodiscard]] option_rates get_rates() const;

        // never less than found(), takes longer
        [[nodiscard]] damage_result found_exactly();
    };
} // user_data

#endif //MHFU_APP_BLADE_SEARCH_H
