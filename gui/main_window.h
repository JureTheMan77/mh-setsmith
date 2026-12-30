//
// The window: the first run with the import of the ISO, then the search form beside the found sets.
//

#ifndef SETSMITH_MAIN_WINDOW_H
#define SETSMITH_MAIN_WINDOW_H

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <QElapsedTimer>
#include <QMainWindow>
#include <QString>

#include "notice_bar.h"
#include "notices/notice_subject.h"
#include "notices/notice_text.h"
#include "app_files.h"
#include "import_runner.h"
#include "extra_runner.h"
#include "fight_control.h"
#include "iso_file.h"
#include "search_runner.h"
#include "data_structures/armor_set.h"
#include "search_session/combination_book.h"
#include "search_session/form_choices.h"
#include "search_session/loaded_game.h"
#include "search_session/search_session.h"
#include "user_data/search_conditions.h"

class QAction;
class QCloseEvent;
class QLabel;
class QLineEdit;
class QMenu;
class QSplitter;
class QMessageBox;
class QProgressBar;
class QPushButton;
class QSettings;
class QStackedWidget;
class QTimer;
class QTabWidget;
class exclusion_list;
class extra_skills_page;
class fight_grid;
class fight_strip;
class game_icons;
class window_tips;
class leave_out_page;
class goal_state;
class owned_page;
class owned_state;
class reason_line;
class results_view;
class saved_search_state;
class saved_searches_page;
class reference_page;
class saved_page;
class search_form;

class main_window : public QMainWindow {
    Q_OBJECT

private:
    app_files files;
    QSettings& settings;
    import_runner runner;
    search_runner searcher;
    extra_runner extras;
    // what may start, what can be saved, the shown search and the rounds of extra skills
    user_data::search_session session;
    // the window fills the form itself, so the current search is not written; also before the first game data
    bool filling_form = true;
    // the ISO of the running import, remembered only when it succeeds
    std::optional<iso_file> importing_iso;
    // it has not begun, the fights are still stopping
    bool import_waits = false;
    // the fights that the import left for later
    fight_control fighter;
    // with those that are simulated by now
    std::shared_ptr<const user_data::monster_list> monsters;
    // set when the user file cannot be used, shown on every page
    std::optional<notices::notice_text> user_data_problem;
    // the error of data_notice came from writing the current search, the next write that works ends it
    bool current_failed = false;
    // the failed import, until the next import
    std::optional<notices::notice_text> import_problem;
    // loaded on the first visit of the search page and after every import that succeeded
    std::shared_ptr<const user_data::loaded_game> game;
    // made with every load of the game data, the empty set without it, handed to every page
    std::shared_ptr<const game_icons> icons;
    // what the results show; the session holds the shown conditions and sets, these two stay here because the icons are a window type
    std::shared_ptr<const user_data::loaded_game> shown_game;
    std::shared_ptr<const game_icons> shown_icons;

    QStackedWidget* pages = nullptr;
    QWidget* welcome_page = nullptr;
    QWidget* importing_page = nullptr;
    QWidget* search_page = nullptr;
    // the game data and the import, and the user file, on the welcome page
    notice_bar* welcome_notice = nullptr;
    notice_bar* welcome_data_notice = nullptr;
    QLabel* import_message = nullptr;
    // above the search page: the game data and the import, the user file, the run
    notice_bar* game_notice = nullptr;
    notice_bar* data_notice = nullptr;
    notice_bar* run_notice = nullptr;
    exclusion_list* exclusions = nullptr;
    search_form* form = nullptr;
    // Sets, Extra skills, Leave out, Owned, Reference and Saved
    QTabWidget* right_tabs = nullptr;
    results_view* results = nullptr;
    extra_skills_page* extra_page = nullptr;
    leave_out_page* leave_out = nullptr;
    // the Owned list of the user file, for the Owned tab and the cards
    owned_state* owned_list = nullptr;
    window_tips* tips = nullptr;
    owned_page* owned = nullptr;
    reference_page* reference = nullptr;
    // the goals of the user file, for the saved sets and Save set on the cards
    goal_state* goal_list = nullptr;
    // the saved searches of the user file, for the saved searches and Save
    saved_search_state* search_list = nullptr;
    // the Saved tab with the saved sets and the saved searches
    saved_page* saved = nullptr;
    saved_searches_page* saved_searches = nullptr;
    // asks before Open replaces a search that is not saved
    QMessageBox* open_question = nullptr;
    int asked_id = 0;
    // at the bottom while fights are missing
    fight_grid* fights_grid = nullptr;
    fight_strip* fights_strip = nullptr;
    QProgressBar* progress = nullptr;
    // percent and time beside the bar
    QLabel* progress_text = nullptr;
    QSplitter* main_splitter = nullptr;
    // the left part has the remembered width or was fitted to a tree of one group, it is not fitted again
    bool left_part_set = false;
    // why Save Search is disabled after a stopped or failed search
    reason_line* save_reason = nullptr;
    QPushButton* stop_button = nullptr;
    // how many sets and how long the search took
    QLabel* result_summary = nullptr;
    QElapsedTimer search_time;
    QLineEdit* save_name = nullptr;
    QPushButton* save_button = nullptr;
    QTimer* live_timer = nullptr;
    // writes the current search a moment after the last change
    QTimer* save_timer = nullptr;
    QAction* action_import_again = nullptr;
    QAction* action_import_other = nullptr;

    void build_pages();
    // the Saved tab follows the game data, its inner tabs are off without a user file
    void set_saved_game();
    void build_search_page();
    void build_fights(QWidget* page);
    void show_fights();
    void build_menus();
    void check_user_data();
    // shows the page the game data file calls for, with a notice above it; reload reads the game data again
    void show_state(bool reload = false);
    // an error of the user file, the actions the player starts clear it first
    void tell_data_problem(const std::exception& failure, notices::file_use use);
    // a search of many branches says so in the notice until the next search
    void tell_branches(std::size_t count);
    // the limits of the shown search that differ from the default, for No sets found
    [[nodiscard]] QString shown_limits() const;
    void update_actions();
    // the current search of the last run into the form, or else the default exclusions
    void fill_current(const user_data::form_choices& choices);
    void save_current(const user_data::search_conditions& conditions);
    void write_waiting_change();
    // empty when the player chose none
    [[nodiscard]] QString chosen_iso();
    void choose_and_import();
    void import_again();
    void end_import();
    // back to the page before the import, a stop is no error
    void import_stopped();
    void import_finished(const std::optional<notices::notice_text>& error);
    void show_live_results();
    void search_finished(const std::shared_ptr<const search_logic::search_result>& result);
    // why the search shown cannot be saved
    void tell_not_saved();
    void show_extra_progress();
    // the bar and the line beside it from done and count units
    void show_progress(std::size_t done, std::size_t count);
    void hide_progress();
    // the progress bar, Stop and the tab of a round of extra thresholds
    void begin_extra_run();
    void extra_finished(const std::shared_ptr<const user_data::extra_result>& result);
    void show_extra_count();

    // rows found on other game data are not shown, nor extended
    void forget_extra();
    // the Extra Skills tab holds only rows of the current search
    void forget_extra_of_other(const user_data::search_conditions& conditions);
    void save_search();
    // every shown set that could be built, in order
    void for_each_shown(std::function_ref<void(const data_structures::armor_set&)> use) const;
    void show_about();
    // once the search page with game data is in view, the left part becomes as wide as a tree of one group needs
    void fit_left_part();

protected:
    void closeEvent(QCloseEvent* event) override;
    void showEvent(QShowEvent* event) override;
    // back in the window, a newer save is told
    void changeEvent(QEvent* event) override;
    bool event(QEvent* event) override;

public:
    main_window(app_files files, QSettings& settings, QWidget* parent = nullptr, import_work work = import_runner::from_iso(), fight_source fights = fight_runner::from_iso);
    // ends a running import and writes a change of the form that is still waiting
    ~main_window() override;

    // the version and what the program does, with game data also its counts, the ISO and the time of the import
    [[nodiscard]] QString about_text() const;

    // the file of texts beside the program is not used, a problem of the user file is told before it
    void tell_broken_texts();

    // public so that the tests can import without the file dialog
    void start_import(const QString& iso);
    // the ISO of the last import in another place goes on with the fights, another one is imported
    void use_iso(const QString& path);
    // public for the tests like start_import, the form shows the conditions
    void start_search(const user_data::search_conditions& conditions);
    // the thresholds that can be added to these conditions, in the Extra skills tab
    void start_extra(const user_data::search_conditions& conditions);
    // the conditions the searchers get: with everything the hunter cannot get left out when the search asks for that
    [[nodiscard]] user_data::search_conditions effective(const user_data::search_conditions& conditions) const;
    // a later round of the Extra skills list, the form stays as it is
    void start_next_round(std::vector<std::vector<std::string>> candidates);
    // the form, the sets and the current search become the saved search, the history starts again
    void open_saved(int id);
    // Open of a card: asks first when the form has skills and is no saved search
    void ask_to_open(int id);

    // "welcome", "importing" or "search"
    [[nodiscard]] QString current_page() const;
    // armor_set::to_string of every shown set, in order, without the saved sets that cannot be built
    [[nodiscard]] std::vector<std::string> result_texts() const;
};

#endif //SETSMITH_MAIN_WINDOW_H
