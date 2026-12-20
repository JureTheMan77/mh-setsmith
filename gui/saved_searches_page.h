//
// The Searches tab of Saved: a card for each saved search, newest first, and Undo of the last deleted ones.
//

#ifndef SETSMITH_SAVED_SEARCHES_PAGE_H
#define SETSMITH_SAVED_SEARCHES_PAGE_H

#include <memory>
#include <vector>

#include <QWidget>

#include "search_session/loaded_game.h"
#include "user_data/saved_search.h"

class QStackedWidget;
class QVBoxLayout;
class empty_state;
class game_icons;
class notice_bar;
class saved_search_state;
class search_card;

class saved_searches_page : public QWidget {
    Q_OBJECT

private:
    saved_search_state* searches;
    std::shared_ptr<const user_data::loaded_game> game;
    std::shared_ptr<const game_icons> icons;
    notice_bar* error = nullptr;
    // the last deleted search and Undo, the ones before it come after it
    notice_bar* undo_bar = nullptr;
    std::vector<user_data::saved_search> deleted;
    QVBoxLayout* list = nullptr;
    QStackedWidget* pages = nullptr;
    empty_state* empty = nullptr;
    std::vector<search_card*> shown;
    bool open_enabled = false;

    // keeps the cards of the searches that stay, adds the new ones and drops the deleted ones
    void follow_searches();
    void show_last_deleted();
    void restore_last();

public:
    explicit saved_searches_page(saved_search_state* searches, QWidget* parent = nullptr);

    // the icon of the empty page comes from the game data
    void set_game(std::shared_ptr<const user_data::loaded_game> new_game, std::shared_ptr<const game_icons> new_icons);
    void set_open_enabled(bool enabled);

    // in the order shown
    [[nodiscard]] const std::vector<search_card*>& cards() const {
        return shown;
    }

Q_SIGNALS:
    void open_requested(int id);
};

#endif //SETSMITH_SAVED_SEARCHES_PAGE_H
