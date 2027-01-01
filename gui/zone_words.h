//
// The words for the areas of a zone and the ways to gather there.
//

#ifndef SETSMITH_ZONE_WORDS_H
#define SETSMITH_ZONE_WORDS_H

#include <set>

#include <QString>

#include "reference/creature_route.h"
#include "reference/zone_page.h"

namespace zone_words {
    // "Area 3", "Camp" or "Secret", empty when the picture does not tell
    [[nodiscard]] QString area_name(const user_data::zone_page& zone, int area);

    // "Camp, Areas 1, 3, Secret"
    [[nodiscard]] QString areas(const user_data::zone_page& zone, const std::set<int>& all);

    // as the map of the game has it: "3", "Camp" or "Secret"
    [[nodiscard]] QString short_name(const user_data::zone_page& zone, int area);

    // "Area 3", "Any area" or that it does not
    [[nodiscard]] QString sleeps(const user_data::zone_page& zone, const user_data::route_sleep& sleep);

    // "8 › 6 › Secret"
    [[nodiscard]] QString route(const user_data::zone_page& zone, const user_data::creature_route& route);

    // a line for every area the monster leaves in several ways, how likely each is, the most likely one first
    [[nodiscard]] QStringList choices(const user_data::zone_page& zone, const user_data::creature_route& route);
    [[nodiscard]] QString way_name(user_data::gather_way way);

    // "20%" or "8–60%"
    [[nodiscard]] QString chance(const user_data::gather_share& share);
}

#endif //SETSMITH_ZONE_WORDS_H
