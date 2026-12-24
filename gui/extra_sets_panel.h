//
// The best set with the extra skills of one row as an open card, with a choice of the branch and of penalties above it
//

#ifndef SETSMITH_EXTRA_SETS_PANEL_H
#define SETSMITH_EXTRA_SETS_PANEL_H

#include <cstddef>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "card_column.h"
#include "card_context.h"
#include "data_structures/armor_set.h"
#include "search_session/extra_combination.h"
#include "search_session/extra_sets.h"

class QPushButton;
class QVBoxLayout;
class extra_sets_queue;
class found_card;
class reason_line;
class tinted_label;

class extra_sets_panel : public card_column {
    Q_OBJECT

private:
    card_context context;
    extra_sets_queue* queue;
    user_data::extra_combination row;
    std::size_t branch = 0;
    // the sets without penalties are shown
    bool clean = false;
    // per branch what its search found
    std::map<std::size_t, std::shared_ptr<const user_data::extra_sets>> known;
    // the branches asked for and not found yet, by ticket
    std::map<int, std::size_t> asked;
    // per branch and choice of penalties, kept so that a card keeps its weapon and ways
    std::map<std::pair<std::size_t, bool>, found_card*> cards;
    QVBoxLayout* rows = nullptr;
    QWidget* penalties = nullptr;
    QPushButton* any_button = nullptr;
    QPushButton* none_button = nullptr;
    tinted_label* waiting = nullptr;
    reason_line* failure = nullptr;

    void build_branches(const std::vector<std::string>& branch_names);
    void build_penalties();
    void choose_branch(std::size_t index);
    void take(int ticket, const std::shared_ptr<const user_data::extra_sets>& sets);
    void show_chosen();
    [[nodiscard]] found_card* card_for(const user_data::extra_sets& sets, const data_structures::armor_set& set);

public:
    // branch_names has a name per branch, less than two show no Branch row
    extra_sets_panel(card_context context, extra_sets_queue* queue, user_data::extra_combination row, const std::vector<std::string>& branch_names,
                     QWidget* parent = nullptr);

    // searches the chosen branch unless it is known or asked for
    void search();

    void refresh_colours() override;

    // the height at this width
    [[nodiscard]] int needed_height(int width) const;

    // no height: a list makes a row at least as high as this, the one at the hinted width is too much for a wide row
    [[nodiscard]] QSize sizeHint() const override;
};

#endif //SETSMITH_EXTRA_SETS_PANEL_H
