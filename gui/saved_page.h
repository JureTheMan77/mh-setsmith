//
// The Saved tab: the saved sets and the saved searches as two inner tabs with their counts.
//

#ifndef SETSMITH_SAVED_PAGE_H
#define SETSMITH_SAVED_PAGE_H

#include <memory>

#include <QWidget>

#include "search_session/loaded_game.h"

class QTabWidget;
class game_icons;
class goal_state;
class owned_state;
class saved_search_state;
class saved_searches_page;
class saved_sets_page;

class saved_page : public QWidget {
    Q_OBJECT

private:
    goal_state* goals;
    saved_search_state* searches;
    QTabWidget* tabs = nullptr;
    saved_sets_page* sets_page = nullptr;
    saved_searches_page* searches_page = nullptr;

    void show_counts();

public:
    saved_page(goal_state* goals, owned_state* owned, saved_search_state* searches, QWidget* parent = nullptr);

    // each inner tab is off without what its page needs
    void set_game(const std::shared_ptr<const user_data::loaded_game>& game, const std::shared_ptr<const game_icons>& icons);

    // true while one of the inner tabs is on
    [[nodiscard]] bool has_enabled_tab() const;

    [[nodiscard]] saved_sets_page* sets() const {
        return sets_page;
    }

    [[nodiscard]] saved_searches_page* searches_list() const {
        return searches_page;
    }
};

#endif //SETSMITH_SAVED_PAGE_H
