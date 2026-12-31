//
// The Reference tab: everything the game data tells of a material, decoration, piece, weapon or quest, with links from one to the other
//

#ifndef SETSMITH_REFERENCE_PAGE_H
#define SETSMITH_REFERENCE_PAGE_H

#include <filesystem>
#include <memory>
#include <optional>
#include <set>

#include <QWidget>

#include "reference/reference_history.h"
#include "reference_data.h"
#include "search_session/loaded_game.h"
#include "shown_gear.h"

class QComboBox;
class QLineEdit;
class QSplitter;
class QStackedWidget;
class QTabBar;
class QToolButton;
class empty_state;
class game_icons;
class reference_list_model;
class reference_list_view;
class reference_panel;

class reference_page : public QWidget {
    Q_OBJECT

private:
    QSplitter* split = nullptr;
    // the user set the width of the list
    bool split_moved = false;
    // a hidden list does not know its height yet
    bool centre_later = false;
    std::shared_ptr<const user_data::loaded_game> game;
    std::shared_ptr<const game_icons> icons;
    std::filesystem::path file; // the game was read from it
    // made when the page is first needed
    std::shared_ptr<reference_data> data;
    user_data::reference_history history;
    std::optional<user_data::reference_subject> shown;
    QToolButton* back = nullptr;
    QToolButton* forward = nullptr;
    QLineEdit* find = nullptr;
    QComboBox* ranks = nullptr;
    QTabBar* kinds = nullptr;
    QComboBox* order = nullptr;
    reference_list_view* list = nullptr;
    QStackedWidget* list_pages = nullptr;
    empty_state* nothing = nullptr;
    reference_list_model* rows = nullptr;
    reference_panel* panel = nullptr;
    std::set<QString> open_groups; // of the quests
    // the page itself moves the tab or the row
    bool moving = false;

    void need_data();
    [[nodiscard]] std::optional<user_data::reference_subject> subject_of(const shown_thing& thing);
    [[nodiscard]] user_data::reference_kind chosen_kind() const;
    [[nodiscard]] user_data::rank_filter chosen_rank() const;
    [[nodiscard]] bool is_searching() const;
    // only where a rank changes something
    void offer_ranks();
    void change_rank();
    // the quests as the user left them, everything a search found
    void unfold();
    // the rows of the chosen tab in the chosen order
    void fill_rows();
    // the whole list of the chosen tab, its first one unless one of the kind is shown
    void show_kind();
    void search();
    // the panel and the row, without a step in the history
    void show_place(const user_data::reference_place& place);
    void select_shown();
    void go(std::optional<user_data::reference_place> (user_data::reference_history::*step)());

protected:
    void showEvent(QShowEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

public:
    explicit reference_page(QWidget* parent = nullptr);

    // disabled without a game, another one empties the history; the rest is read from the file when the page is first needed
    void set_game(std::shared_ptr<const user_data::loaded_game> new_game, std::shared_ptr<const game_icons> new_icons, const std::filesystem::path& new_file);

    // the bits of the quests the hunter of the save cleared, empty without a save
    void set_cleared(const std::set<int>& bits);

    // another monster is simulated, its ways are in the file
    void read_new_routes();

    // whether open has something to show
    [[nodiscard]] bool knows(const shown_thing& thing);

    // a step in the history, a search stays while it has the thing; nothing happens for what the page does not know
    void open(const shown_thing& thing);
    void open(const user_data::reference_subject& subject);

private:
    // a zone shows where the sought items and monsters are
    void open(const user_data::reference_subject& subject, const std::vector<user_data::reference_subject>& sought);
    void open_link(const user_data::reference_subject& subject);
};

#endif //SETSMITH_REFERENCE_PAGE_H
