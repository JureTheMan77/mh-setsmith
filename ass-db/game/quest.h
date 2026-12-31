//
// A quest as the game shows it, with what it gives.
//

#ifndef MHFU_ASS_DB_QUEST_H
#define MHFU_ASS_DB_QUEST_H

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

#include "picture_spot.h"

#include "chance_list.h"

namespace game {
    // what decides which items the monsters and the zones give
    enum class guide_rank { first, low, high, g, treasure, training };

    enum class quest_giver { village, nekoht, guild, event, challenge, treasure, training };

    // main and extra are always paid, slain when the target was killed, the rest for at least or within so much
    enum class reward_kind { main, extra, slain, hunted, minutes, points };

    struct quest_reward {
        reward_kind kind;
        int condition; // how many are hunted, minutes or points, otherwise 0
        chance_list list;
    };

    // of the box at the camp
    struct supply {
        int item_index;
        int amount;

        bool operator==(const supply&) const = default;
    };

    // one of the monsters of a quest, a small one can stand in it only for a time
    struct quest_creature {
        int kind = 0;
        int row = 0; // of the table with its strength
        int room = 0; // as the game counts them over all maps
        double x = 0; // in the room
        double z = 0;
        int area = 0; // of the map, 0 is the camp
        int health = 0;
        picture_spot spot = {};
        std::string record = {}; // as the game hands it over to make the monster
        std::optional<std::size_t> route = {}; // of a large one, its place in data::routes, nothing on a map with a single area
    };

    enum class gather_kind { gather, mine, bugs };

    // where a hunter gathers in a quest
    struct quest_point {
        int area = 0;
        gather_kind kind = gather_kind::gather;
        double x = 0; // in the room
        double z = 0;
        chance_list list = {}; // adds up to less than 100 when it sometimes gives nothing
        picture_spot spot = {};
    };

    // a monster the hunter has to slay or capture
    struct quest_target {
        int kind;
        int count;
    };

    enum class quest_type { slaying, gathering, hunting, special, treasure, epic };

    // a list of quests holds only the number and the name, the file of the quest the rest
    struct quest {
        int id = 0;
        std::string name = {};
        guide_rank rank = guide_rank::low;
        quest_giver giver = quest_giver::village;
        quest_type type = quest_type::slaying;
        int stars = 1; // 9 to 11 of the guild are G1 to G3
        int map = 0;
        std::string goal = {}; // the texts keep the line breaks of the game
        std::string failure = {};
        std::string description = {};
        std::string monsters = {}; // as the card of the quest names them
        std::string client = {};
        int fee = 0;
        int reward = 0;
        int penalty = 0; // for every faint
        int frames = 0; // until it is lost
        std::string requirement = {}; // empty when everyone may go
        std::vector<quest_reward> rewards = {};
        std::vector<supply> supplies = {};
        int stage = 0; // of the table with the strength of the monsters
        std::vector<quest_creature> creatures = {};
        std::vector<quest_target> targets = {}; // nothing when only items or the time count
        std::vector<quest_point> points = {};
        std::optional<int> clear_bit = {}; // of the save, nothing for the ones the game does not note
    };
}

#endif //MHFU_ASS_DB_QUEST_H
