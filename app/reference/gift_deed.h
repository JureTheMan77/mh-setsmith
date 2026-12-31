//
// What a villager counts before a gift, other than quests.
//

#ifndef MHFU_APP_GIFT_DEED_H
#define MHFU_APP_GIFT_DEED_H

namespace user_data {
    // The rewards are the zenny of quests with hunters whose card one has, the first two with the same hunter for the first five times and then further,
    // the others with all of them together.
    enum class gift_deed { alchemy, slain, points_spent, meals, comrade_level, comrade_given, rewards_with_one, rewards_with_one_further, rewards, rewards_by_rank };
} // user_data

#endif //MHFU_APP_GIFT_DEED_H
