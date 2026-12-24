//
// A goal of the saved sets: its progress in the header, its name, Delete and choices written to the goals at once
//

#ifndef SETSMITH_GOAL_CARD_H
#define SETSMITH_GOAL_CARD_H

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "card_set.h"
#include "game_icons.h"
#include "search_session/loaded_game.h"
#include "search_session/set_cost.h"
#include "set_card.h"
#include "user_data/resolved_goal.h"
#include "user_data/saved_set.h"

class QHBoxLayout;
class QLabel;
class goal_state;
class owned_state;
class set_body;

class goal_card : public set_card {
    Q_OBJECT

private:
    // the goal the game data builds, nothing when it misses a name
    std::optional<card_set> content;
    // the saved set and the names it misses, when the game data cannot build it
    std::optional<user_data::saved_set> missing_set;
    std::vector<std::string> missing_names;
    std::shared_ptr<const user_data::loaded_game> game;
    std::shared_ptr<const game_icons> icons;
    owned_state* owned;
    goal_state* goals;
    int goal;
    QString title_text;
    // the name an emptied name field gives
    std::string fallback_name;
    QLabel* defence = nullptr;
    QLabel* title = nullptr;
    QLabel* progress = nullptr;
    QHBoxLayout* goal_icons = nullptr;
    std::vector<QLabel*> goal_icon_labels;
    set_body* built = nullptr;

    void build_header();
    void build_missing_header();
    // the cost of the folded card with the weapon and ways of its body, nothing when it cannot be computed
    [[nodiscard]] std::optional<user_data::set_cost> goal_cost() const;
    void show_progress(const std::optional<user_data::set_cost>& cost);
    // the name and Delete above the pieces
    [[nodiscard]] QWidget* name_row();

protected:
    [[nodiscard]] QWidget* build_body() override;
    void toggled() override;

public:
    goal_card(const user_data::resolved_goal& goal, std::shared_ptr<const user_data::loaded_game> game, std::shared_ptr<const game_icons> icons, owned_state* owned,
              goal_state* goals, QWidget* parent = nullptr);
    [[nodiscard]] int goal_id() const {
        return goal;
    }
};

#endif //SETSMITH_GOAL_CARD_H
