//
// Where a quest stands: who gives it, its rank and its stars.
//

#ifndef MHFU_APP_QUEST_SIGN_H
#define MHFU_APP_QUEST_SIGN_H

#include <compare>

#include "guide_rank.h"
#include "quest_giver.h"

namespace user_data {
    // the headings of the list of quests, the village and the guild stay apart
    enum class quest_section { village, nekoht, guild_low, guild_high, guild_g, event, challenge, treasure, training };

    class quest_sign {
    private:
        //// these fields cannot be changed
        quest_giver giver;
        guide_rank rank;
        int stars;
        ////

    public:
        quest_sign(const quest_giver giver, const guide_rank rank, const int stars) : giver(giver), rank(rank), stars(stars) {
        }

        [[nodiscard]] quest_giver get_giver() const {
            return giver;
        }

        [[nodiscard]] guide_rank get_rank() const {
            return rank;
        }

        // 9 to 11 of the guild and the events are G1 to G3
        [[nodiscard]] int get_stars() const {
            return stars;
        }

        [[nodiscard]] quest_section get_section() const {
            switch (giver) {
                case quest_giver::village: return quest_section::village;
                case quest_giver::nekoht: return quest_section::nekoht;
                case quest_giver::event: return quest_section::event;
                case quest_giver::challenge: return quest_section::challenge;
                case quest_giver::treasure: return quest_section::treasure;
                case quest_giver::training: return quest_section::training;
                case quest_giver::guild: break;
            }
            return rank == guide_rank::g ? quest_section::guild_g : rank == guide_rank::high ? quest_section::guild_high : quest_section::guild_low;
        }

        [[nodiscard]] auto operator<=>(const quest_sign&) const = default;
    };
} // user_data

#endif //MHFU_APP_QUEST_SIGN_H
