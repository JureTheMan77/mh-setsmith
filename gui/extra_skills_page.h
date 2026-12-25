//
// The Extra skills tab of the window: the combinations of thresholds that can be added to the chosen ones
//

#ifndef SETSMITH_EXTRA_SKILLS_PAGE_H
#define SETSMITH_EXTRA_SKILLS_PAGE_H

#include <cstddef>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include <QIcon>
#include <QTimer>
#include <QWidget>

#include "card_context.h"
#include "extra_sets_queue.h"
#include "skill_icons.h"

#include "search_session/combination_book.h"
#include "search_session/extra_combination.h"
#include "search_session/extra_result.h"

class QLabel;
class QPushButton;
class QStackedWidget;
class QTreeWidget;
class QTreeWidgetItem;
class empty_state;
class extra_sets_panel;
class game_icons;

// the Extra skills tab: one row per combination, a click opens its best set, a double click adds it to the form, +1 searches one threshold more
class extra_skills_page : public QWidget {
    Q_OBJECT

private:
    QLabel* for_label = nullptr;
    QLabel* state = nullptr;
    QPushButton* next_all = nullptr;
    QTreeWidget* list = nullptr;
    QStackedWidget* pages = nullptr;
    empty_state* empty = nullptr;
    std::shared_ptr<const game_icons> icons;
    std::shared_ptr<const skill_icons> skills_drawn;
    // the names of the branches of the condition, none for a condition of one branch
    std::vector<std::string> branches;
    // the defence of the best set without extra skills, kept for the later rounds
    std::optional<int> base_defence;
    // what the hunter and the weapon of the search add to every defence, the rows keep and sort those of the armor
    int beside_armor = 0;
    // nothing: the rows do not open
    std::optional<card_context> cards;
    // the panels made so far, each in the only child of its row
    std::map<extra_sets_panel*, QTreeWidgetItem*> panels;
    // the rows with buttons, those in view and a few around them: the list moves every button on each layout
    std::set<QTreeWidgetItem*> dressed;
    QTimer dress_again;
    // what +1 asks, nothing while no round can start
    const user_data::combination_book* round_book = nullptr;
    // how many levels each skill adds, one for a name that is not here
    std::map<std::string, int> levels;
    // the count of levels of the first row, a row with another one shows the + column
    std::optional<int> first_count;
    // the rows of the running round already in the list
    std::size_t shown = 0;
    bool has_run = false;
    bool first_round = true;
    bool can_add = true;
    // a new height of a row does not move the widgets of the list, one layout does it for all the changes at once
    QTimer place_widgets;
    // the row opened last, until its card is made and in view
    QTreeWidgetItem* opened = nullptr;
    // the row that stays where it is while heights change, and its place
    const QTreeWidgetItem* held = nullptr;
    int held_top = 0;
    // the searches of the panels
    extra_sets_queue queue;

    // the rows with their panels and searches
    void clear_rows();
    [[nodiscard]] QTreeWidgetItem* make_row(const user_data::extra_combination& combination);
    // buttons for the rows in view, none for the others
    void dress_rows();
    void dress_row(QTreeWidgetItem* item);
    // before a button is disabled or goes: Qt would hand its focus on to another row, and the list would scroll there
    void take_focus_from(const QWidget* button);
    // whether +1 finds anything for the row; a row with nothing left stays so and is not asked about again
    [[nodiscard]] bool has_next_round(QTreeWidgetItem* item) const;
    void update_next_button(QTreeWidgetItem* item);
    void show_defence(QTreeWidgetItem* item) const;
    // how many branches reach the row, muted when all do
    void show_branches(QTreeWidgetItem* item) const;
    // the icons of all the skills side by side
    [[nodiscard]] QIcon icon_of(const std::vector<std::string>& skills) const;
    void open_row(QTreeWidgetItem* item);
    // the row as high as its panel needs at the width of the list
    void fit(const extra_sets_panel* panel, QTreeWidgetItem* place);
    // remembers what stays in place until place_rows: the row opened last, else the one at the top
    void hold_place();
    // the widgets at the new heights of the rows, what the player reads stays in place and the card of the row opened last comes into view
    void place_rows();
    [[nodiscard]] bool is_in_list(const QTreeWidgetItem* item) const;
    void choose(const QTreeWidgetItem* item);
    void show_empty();

public:
    explicit extra_skills_page(QWidget* parent = nullptr);
    ~extra_skills_page() override;

    // the page as before the first run
    void clear();

    // the icon of the empty state, an empty set without game data
    void set_icons(std::shared_ptr<const game_icons> new_icons);

    // the condition of a first round as text, an empty list without branches
    void show_running(const std::string& condition);

    // more than one name shows the Branches column
    void set_branch_names(const std::vector<std::string>& names);

    // a later round adds its rows to the list
    void begin_round();

    // the stop is asked for, the round ends at the next check of its workers
    void show_stopping();

    // the combinations the running round found so far
    void show_found(const std::vector<user_data::extra_combination>& found);

    void show_finished(const user_data::extra_result& result, double seconds);

    // the rows found until the failure stay, the window tells why in its notice
    void show_failed(const std::vector<user_data::extra_combination>& found);

    // the icons in front of the skills, none without game data
    void set_skill_icons(std::shared_ptr<const skill_icons> new_icons);

    // the rows added from now on open into their best set, made with this; show_running and clear forget it
    void set_cards(card_context context);

    // the levels the rows added from now on count in the + column; show_running and clear forget them
    void set_levels(std::map<std::string, int> new_levels);

    // the defence of the best set without extra skills, the rows tell how much less they have
    void set_base_defence(int defence);

    // nothing is added while the form is locked, the rows still open
    void set_adding_enabled(bool enabled);

    // +1 of a row and +1 for all only while idle, after a finished first round and with a combination left to search;
    // the page keeps the book until the next call, show_running or clear
    void update_round_buttons(const user_data::combination_book* book, bool idle);

    // the rows, nothing before the first run
    [[nodiscard]] std::optional<std::size_t> found_count() const;

    bool eventFilter(QObject* watched, QEvent* event) override;

Q_SIGNALS:
    void combination_chosen(const std::vector<std::string>& combination);
    void next_round_requested(const std::vector<std::string>& combination);
    void next_round_for_all_requested();
};

#endif //SETSMITH_EXTRA_SKILLS_PAGE_H
