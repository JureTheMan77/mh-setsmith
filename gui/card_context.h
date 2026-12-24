//
// What every card of one search is made with: the game data, the conditions and the lists of the window the card writes to
//

#ifndef SETSMITH_CARD_CONTEXT_H
#define SETSMITH_CARD_CONTEXT_H

#include <memory>
#include <utility>

#include "game_icons.h"
#include "search_session/loaded_game.h"
#include "user_data/search_conditions.h"

class exclusion_list;
class goal_state;
class owned_state;

class card_context {
private:
    std::shared_ptr<const user_data::loaded_game> game;
    std::shared_ptr<const game_icons> icons;
    user_data::search_conditions conditions;
    exclusion_list* exclusions;
    // nothing: the hunter has nothing
    owned_state* owned;
    // nothing: no Save Set
    goal_state* goals;

public:
    card_context(std::shared_ptr<const user_data::loaded_game> game, std::shared_ptr<const game_icons> icons, user_data::search_conditions conditions,
                 exclusion_list* exclusions, owned_state* owned, goal_state* goals)
        : game(std::move(game)), icons(std::move(icons)), conditions(std::move(conditions)), exclusions(exclusions), owned(owned), goals(goals) {
    }

    [[nodiscard]] const std::shared_ptr<const user_data::loaded_game>& get_game() const {
        return game;
    }

    [[nodiscard]] const std::shared_ptr<const game_icons>& get_icons() const {
        return icons;
    }

    [[nodiscard]] const user_data::search_conditions& get_conditions() const {
        return conditions;
    }

    [[nodiscard]] exclusion_list* get_exclusions() const {
        return exclusions;
    }

    [[nodiscard]] owned_state* get_owned() const {
        return owned;
    }

    [[nodiscard]] goal_state* get_goals() const {
        return goals;
    }
};

#endif //SETSMITH_CARD_CONTEXT_H
