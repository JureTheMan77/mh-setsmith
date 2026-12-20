//
// The Sets tab of Saved: one goal card per goal of the user file, newest first.
//

#ifndef SETSMITH_SAVED_SETS_PAGE_H
#define SETSMITH_SAVED_SETS_PAGE_H

#include <memory>
#include <vector>

#include <QWidget>

#include "search_session/loaded_game.h"
#include "user_data/goal_set.h"

class notice_bar;
class QLabel;
class QStackedWidget;
class QVBoxLayout;
class empty_state;
class game_icons;
class goal_state;
class owned_state;
class goal_card;

class saved_sets_page : public QWidget {
    Q_OBJECT

private:
    goal_state* goals;
    owned_state* owned;
    std::shared_ptr<const user_data::loaded_game> game;
    std::shared_ptr<const game_icons> icons;
    notice_bar* error = nullptr;
    // the last deleted goal and Undo, the ones before it come after it
    notice_bar* undo_bar = nullptr;
    std::vector<user_data::goal_set> deleted;
    QVBoxLayout* list = nullptr;
    QStackedWidget* pages = nullptr;
    empty_state* empty = nullptr;
    std::vector<goal_card*> shown;

    // keeps the cards of the goals that stay, adds the new ones and drops the deleted ones
    void follow_goals();
    void drop(goal_card* card);
    void show_last_deleted();
    void restore_last();

public:
    saved_sets_page(goal_state* goals, owned_state* owned, QWidget* parent = nullptr);

    // without game data or without a user file the page is off and empty
    void set_game(std::shared_ptr<const user_data::loaded_game> new_game, std::shared_ptr<const game_icons> new_icons);

    // in the order shown
    [[nodiscard]] const std::vector<goal_card*>& cards() const {
        return shown;
    }
};

#endif //SETSMITH_SAVED_SETS_PAGE_H
