//
// The icon of a skill in a list: a decoration in its colour, or armor in the colour of its rarity when no decoration gives the skill
//

#ifndef SETSMITH_SKILL_ICONS_H
#define SETSMITH_SKILL_ICONS_H

#include <map>
#include <memory>
#include <string>

#include <QIcon>

#include "game_icons.h"
#include "search_session/loaded_game.h"
#include "search_session/skill_look.h"

class skill_icons {
private:
    std::map<std::string, user_data::skill_look> looks;
    std::shared_ptr<const game_icons> icons;

public:
    static constexpr int SIZE = 16;

    // without a game every icon is null
    skill_icons(const user_data::loaded_game* game, std::shared_ptr<const game_icons> icons);

    // null for a negative skill and an unknown name
    [[nodiscard]] QIcon icon_of(const std::string& threshold) const;
};

#endif //SETSMITH_SKILL_ICONS_H
