#ifndef SETSMITH_RESULTS_VIEW_H
#define SETSMITH_RESULTS_VIEW_H

#include <memory>
#include <optional>
#include <vector>

#include <QString>
#include <QWidget>

#include "data_structures/armor_set.h"
#include "search_logic/search_result.h"
#include "search_session/loaded_game.h"
#include "user_data/missing_name.h"
#include "user_data/saved_set.h"
#include "user_data/search_conditions.h"

class QLabel;
class QPushButton;
class QStackedWidget;
class QVBoxLayout;
class empty_state;
class exclusion_list;
class game_icons;
class goal_state;
class owned_state;
class set_card;

// the found sets as cards, built 200 at a time
class results_view : public QWidget {
    Q_OBJECT

private:
    static constexpr std::size_t PAGE = 200;
    // a finished search is shared with the window, not copied
    std::shared_ptr<const search_logic::search_result> result;
    std::vector<std::optional<data_structures::armor_set>> sets;
    std::vector<user_data::saved_set> saved;
    std::vector<user_data::missing_name> missing;
    std::shared_ptr<const user_data::loaded_game> game;
    // the icons of that game, the cards are drawn with them
    std::shared_ptr<const game_icons> card_icons;
    std::optional<user_data::search_conditions> conditions;
    std::vector<set_card*> cards;
    // the next sets of a running search replace the cards
    bool live = false;
    exclusion_list* exclusions;
    owned_state* owned;
    goal_state* goals;
    QLabel* state = nullptr;
    QLabel* missing_notice = nullptr;
    QVBoxLayout* list = nullptr;
    QPushButton* more = nullptr;
    QStackedWidget* pages = nullptr;
    empty_state* empty = nullptr;
    std::shared_ptr<const game_icons> icons;
    // the line under No sets found, nothing while No search yet shows
    std::optional<QString> no_sets_limits;
    // the form holds the current search of the last session, its sets are not shown
    bool search_again = false;

    void add_cards();
    void clear_cards();
    void show_empty();

public:
    explicit results_view(exclusion_list* exclusions, owned_state* owned = nullptr, goal_state* goals = nullptr, QWidget* parent = nullptr);
    // one entry per set, nothing where the saved set cannot be built; saved is empty for a new search and as long as sets for an opened one;
    // the cards of a running search are live
    void show_sets(const std::vector<std::optional<data_structures::armor_set>>& sets, const std::vector<user_data::saved_set>& saved,
                   const std::vector<user_data::missing_name>& missing, std::shared_ptr<const user_data::loaded_game> game, std::shared_ptr<const game_icons> shown_icons,
                   const user_data::search_conditions& conditions, bool live = false);
    // the names a search used that the game data does not have, an empty list hides the notice
    void show_missing(const std::vector<user_data::missing_name>& missing);
    // the sets of a finished search, the view keeps the result
    void show_result(std::shared_ptr<const search_logic::search_result> result, std::shared_ptr<const user_data::loaded_game> game, std::shared_ptr<const game_icons> shown_icons,
                     const user_data::search_conditions& conditions);
    // nothing for a saved set that cannot be built
    [[nodiscard]] const data_structures::armor_set* set_at(std::size_t index) const;
    // the icon of the empty states, an empty set without game data
    void set_icons(std::shared_ptr<const game_icons> new_icons);
    // the list gives way to its empty state until the next sets
    void show_no_search();
    // limits is the line under the title, empty for none
    void show_no_sets(const QString& limits);
    // the empty state offers Search for the current search
    void show_search_again();
    // "Searching", "Stopping", "Stopped", or empty
    void set_state_text(const QString& text);
    [[nodiscard]] std::size_t set_count() const;
    // the cards built so far, in order
    [[nodiscard]] std::vector<QString> shown_headers() const;

Q_SIGNALS:
    void search_again_requested();
};

#endif //SETSMITH_RESULTS_VIEW_H
