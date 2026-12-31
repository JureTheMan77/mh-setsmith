//
// What the monsters give: carved, dropped, captured and broken off, from the overlay game_sub.
//

#ifndef MHFU_ASS_DB_CARVE_READER_H
#define MHFU_ASS_DB_CARVE_READER_H

#include <map>
#include <set>
#include <string>
#include <vector>

#include "creature.h"
#include "loaded_module.h"

namespace game {
    // The ranks a kind is met in. The game fills the lists of the others with something that is never given.
    using lived_ranks = std::map<int, std::set<guide_rank>>;

    [[nodiscard]] std::vector<carve> read_carves(const loaded_module& sub, const lived_ranks& ranks, const std::vector<std::string>& item_names);
    [[nodiscard]] std::vector<creature_reward> read_creature_rewards(const loaded_module& sub, const lived_ranks& ranks, const std::vector<creature>& creatures, const std::vector<std::string>& item_names);
}

#endif //MHFU_ASS_DB_CARVE_READER_H
