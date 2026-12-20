//
// The Extra skills tab of the window: the combinations of thresholds that can be added to the chosen ones
//

#ifndef SETSMITH_EXTRA_SKILLS_PAGE_H
#define SETSMITH_EXTRA_SKILLS_PAGE_H

#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <QWidget>

#include "search_session/combination_book.h"
#include "search_session/extra_combination.h"
#include "search_session/extra_result.h"

class QLabel;
class QPushButton;
class QStackedWidget;
class QTreeWidget;
class QTreeWidgetItem;
class empty_state;
class game_icons;

// the Extra skills tab: one row per combination, a click adds it to the form, +1 searches one threshold more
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
    // the names of the branches of the condition, none for a condition of one branch
    std::vector<std::string> branches;
    // the rows of the running round already in the list
    std::size_t shown = 0;
    bool has_run = false;
    bool first_round = true;

    void add_row(const user_data::extra_combination& combination);
    // the Branches cell and a child per branch from the defences the row keeps
    void show_branches(QTreeWidgetItem* item) const;
    void show_empty();

public:
    explicit extra_skills_page(QWidget* parent = nullptr);

    // the page as before the first run
    void clear();

    // the icon of the empty state, an empty set without game data
    void set_icons(std::shared_ptr<const game_icons> new_icons);

    // the condition of a first round as text, an empty list without branches
    void show_running(const std::string& condition);

    // more than one name shows the Branches column and a child per branch under every row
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

    // +1 found every combination of its round searched already
    void show_nothing_left();

    // a disabled list shows that a click adds nothing
    void set_list_enabled(bool enabled);

    // +1 of a row and +1 for all only while idle and after a finished first round
    void update_round_buttons(const user_data::combination_book* book, bool idle);

    // the rows, nothing before the first run
    [[nodiscard]] std::optional<std::size_t> found_count() const;

Q_SIGNALS:
    void combination_chosen(const std::vector<std::string>& combination);
    void next_round_requested(const std::vector<std::string>& combination);
    void next_round_for_all_requested();
};

#endif //SETSMITH_EXTRA_SKILLS_PAGE_H
