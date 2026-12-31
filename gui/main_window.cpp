#include "main_window.h"

#include <algorithm>
#include <chrono>
#include <exception>
#include <utility>

#include <QIcon>
#include <QAction>
#include <QCloseEvent>
#include <QCoreApplication>
#include <QDateTime>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMenuBar>
#include <QMessageBox>
#include <QProgressBar>
#include <QScopeGuard>
#include <QScopedValueRollback>
#include <QPushButton>
#include <QScrollArea>
#include <QSettings>
#include <QSplitter>
#include <QStackedWidget>
#include <QTabWidget>
#include <QTimer>
#include <QVBoxLayout>

#include "card_colours.h"
#include "card_parts.h"
#include "colour_refresh.h"
#include "name_length.h"
#include "exclusion_kind.h"
#include "exclusion_list.h"
#include "extra_skills_page.h"
#include "fight_grid.h"
#include "fight_strip.h"
#include "fight_words.h"
#include "game_data_status/inspect.h"
#include "game_icons.h"
#include "goal_state.h"
#include "window_tips.h"
#include "leave_out_page.h"
#include "monster_state.h"
#include "notices/limits_line.h"
#include "notices/progress_line.h"
#include "notices/text_of.h"
#include "owned_page.h"
#include "owned_state.h"
#include "reason_line.h"
#include "results_view.h"
#include "saved_search_state.h"
#include "saved_searches_page.h"
#include "reference_opener.h"
#include "reference_page.h"
#include "saved_page.h"
#include "search_form.h"
#include "skill_icons.h"
#include "tinted_label.h"
#include "window_texts.h"
#include "search_session/form_choices.h"
#include "user_data/threshold_choice.h"
#include "user_data/condition_tree.h"
#include "user_data/conversion.h"
#include "search_session/out_of_reach.h"
#include "user_data/newer_file_error.h"
#include "user_data/current_search.h"
#include "user_data/saved_searches.h"
#include "user_data/user_file.h"

using namespace Qt::Literals::StringLiterals;

namespace {
    const QString FINISHED_AT = "import/finished_at";
    const QString WINDOW_GEOMETRY = "window/geometry";
    const QString WINDOW_SPLITTER = "window/splitter";
    const QString SKILLS_SPLITTER = "window/skills_splitter";

    QLabel* named_label(const char* name, QLabel* label) {
        label->setObjectName(name);
        label->setWordWrap(true);
        label->setTextInteractionFlags(Qt::TextSelectableByMouse);
        return label;
    }

    QLabel* named_label(const char* name, QWidget* parent) {
        return named_label(name, new QLabel(parent));
    }

    QString local_time(const std::string& utc) {
        const QDateTime time = QDateTime::fromString(QString::fromStdString(utc), Qt::ISODate);
        return time.isValid() ? QLocale().toString(time.toLocalTime(), QLocale::ShortFormat) : QString::fromStdString(utc);
    }

    // the conditions with only the highest chosen threshold of each skill in each group, the way the form keeps them
    user_data::search_conditions highest_thresholds(const user_data::search_conditions& conditions, const data_structures::game_data& data) {
        const user_data::condition_group& tree = conditions.get_condition();
        return conditions.with_condition(user_data::highest_in_each_group(tree, data.thresholds_of_names(user_data::leaf_names(tree))));
    }

}

main_window::main_window(app_files files, QSettings& settings, QWidget* parent, import_work work, fight_source fights) : QMainWindow(parent), files(std::move(files)), settings(settings), runner(std::move(work)), fighter(settings, std::move(fights)), icons(game_icons::none()) {
    setWindowTitle(qtTrId("window.title"));
    resize(1280, 820);
    tips = new window_tips(this);
    build_pages();
    tips->set_owned(owned_list);
    build_menus();
    connect(&runner, &import_runner::progress, this, [this](const QString& line) {
        import_message->setText(line);
    });
    connect(&runner, &import_runner::finished, this, &main_window::import_finished);
    connect(&runner, &import_runner::stopped, this, &main_window::import_stopped);
    connect(&fighter, &fight_control::changed, this, &main_window::show_fights);
    connect(&fighter, &fight_control::simulated, this, [this](const std::shared_ptr<const user_data::monster_list>& list) {
        monsters = list;
        owned_list->get_monster()->set_monsters(list);
        reference->read_new_routes();
    });
    connect(owned_list->get_monster(), &monster_state::changed, &fighter, [this] {
        fighter.choose(owned_list->get_monster()->get().get_name());
        show_fights();
    });
    connect(&searcher, &search_runner::finished, this, &main_window::search_finished);
    connect(&extras, &extra_runner::finished, this, &main_window::extra_finished);
    check_user_data();
    if (!user_data_problem) {
        owned->set_store_file(this->files.get_user_data());
        goal_list->set_file(this->files.get_user_data());
        search_list->set_file(this->files.get_user_data());
    }
    show_state();
    // a state that does not restore leaves the defaults
    (void) restoreGeometry(settings.value(WINDOW_GEOMETRY).toByteArray());
    left_part_set = main_splitter->restoreState(settings.value(WINDOW_SPLITTER).toByteArray());
    form->restore_skills_layout(settings.value(SKILLS_SPLITTER).toByteArray());
}

void main_window::set_saved_game() {
    saved->set_game(game, icons);
    right_tabs->setTabEnabled(right_tabs->indexOf(saved), saved->has_enabled_tab());
}

void main_window::build_pages() {
    pages = new QStackedWidget(this);
    setCentralWidget(pages);

    welcome_page = new QWidget(pages);
    auto* welcome_layout = new QVBoxLayout(welcome_page);
    auto* welcome_text = new QLabel(qtTrId("welcome.text"), welcome_page);
    welcome_text->setWordWrap(true);
    welcome_text->setAlignment(Qt::AlignCenter);
    welcome_notice = new notice_bar(welcome_page);
    welcome_notice->setObjectName("welcome_notice");
    connect(welcome_notice, &notice_bar::action_clicked, this, &main_window::import_again);
    welcome_data_notice = new notice_bar(welcome_page);
    welcome_data_notice->setObjectName("welcome_data_notice");
    auto* choose = new QPushButton(qtTrId("import.choose-iso"), welcome_page);
    connect(choose, &QPushButton::clicked, this, &main_window::choose_and_import);
    welcome_layout->addWidget(welcome_notice);
    welcome_layout->addWidget(welcome_data_notice);
    welcome_layout->addStretch();
    welcome_layout->addWidget(welcome_text);
    welcome_layout->addWidget(choose, 0, Qt::AlignHCenter);
    welcome_layout->addStretch();
    pages->addWidget(welcome_page);

    importing_page = new QWidget(pages);
    auto* importing_layout = new QVBoxLayout(importing_page);
    auto* busy = new QProgressBar(importing_page);
    // it takes a second, the fights come after it
    busy->setRange(0, 0);
    import_message = named_label("import_message", importing_page);
    importing_layout->addWidget(new QLabel(qtTrId("import.running"), importing_page));
    importing_layout->addWidget(busy);
    importing_layout->addWidget(import_message);
    importing_layout->addStretch();
    pages->addWidget(importing_page);

    build_search_page();
}

void main_window::build_search_page() {
    search_page = new QWidget(pages);
    auto* layout = new QVBoxLayout(search_page);
    game_notice = new notice_bar(search_page);
    game_notice->setObjectName("game_notice");
    connect(game_notice, &notice_bar::action_clicked, this, &main_window::import_again);
    data_notice = new notice_bar(search_page);
    data_notice->setObjectName("data_notice");
    run_notice = new notice_bar(search_page);
    run_notice->setObjectName("run_notice");
    for (notice_bar* bar : {game_notice, data_notice, run_notice}) {
        layout->addWidget(bar);
    }

    main_splitter = new QSplitter(Qt::Horizontal, search_page);
    main_splitter->setObjectName("main_splitter");
    auto* splitter = main_splitter;
    auto* form_scroll = new QScrollArea(splitter);
    form_scroll->setWidgetResizable(true);
    form_scroll->setFrameShape(QFrame::NoFrame);
    exclusions = new exclusion_list(this);
    exclusions->setObjectName("exclusions");
    form = new search_form(exclusions, form_scroll);
    form->setObjectName("search_form");
    form_scroll->setWidget(form);
    connect(form, &search_form::search_requested, this, [this] { start_search(form->conditions()); });
    connect(form, &search_form::extra_requested, this, [this] { start_extra(form->conditions()); });
    // the exclusions reach it through the form; one write after a pause, not one per keystroke
    save_timer = new QTimer(this);
    save_timer->setSingleShot(true);
    save_timer->setInterval(500);
    connect(save_timer, &QTimer::timeout, this, [this] { save_current(form->conditions()); });
    connect(form, &search_form::changed, this, [this] {
        if (!filling_form) {
            save_timer->start();
        }
    });

    auto* right = new QWidget(splitter);
    auto* right_layout = new QVBoxLayout(right);
    right_layout->setContentsMargins(6, 0, 0, 0);
    auto* bar = new QHBoxLayout();
    progress = new QProgressBar(right);
    progress->setObjectName("progress");
    progress->setMaximumWidth(260);
    progress->setTextVisible(false);
    progress->hide();
    progress_text = named_label("progress_text", new tinted_label(muted_colour, right));
    progress_text->setWordWrap(false);
    progress_text->hide();
    stop_button = new QPushButton(qtTrId("search.stop"), right);
    stop_button->setObjectName("stop_button");
    stop_button->setIcon(QIcon::fromTheme("process-stop"));
    stop_button->hide();
    connect(stop_button, &QPushButton::clicked, this, [this] {
        stop_button->setEnabled(false);
        if (session.is_searching()) {
            results->set_state_text(qtTrId("search.stopping"));
        }
        if (session.is_extra_searching()) {
            extra_page->show_stopping();
        }
        searcher.stop();
        extras.stop();
    });
    result_summary = new tinted_label(muted_colour, right);
    result_summary->setObjectName("result_summary");
    save_name = new QLineEdit(right);
    save_name->setObjectName("save_name");
    save_name->setMaxLength(NAME_LENGTH);
    save_name->setPlaceholderText(qtTrId("search.name"));
    // the window is named after the search shown
    connect(save_name, &QLineEdit::textChanged, this, [this](const QString& text) {
        const QString name = text.trimmed();
        setWindowTitle(name.isEmpty() ? qtTrId("window.title") : qtTrId("window.title-of-search").arg(name));
    });
    // nothing to save before the first search
    save_name->hide();
    save_name->setMinimumWidth(260);
    save_button = new QPushButton(qtTrId("search.save"), right);
    save_button->setObjectName("save_button");
    save_button->setIcon(QIcon::fromTheme("document-save"));
    save_button->setEnabled(false);
    save_button->hide();
    connect(save_button, &QPushButton::clicked, this, &main_window::save_search);
    connect(save_name, &QLineEdit::returnPressed, save_button, &QPushButton::click);
    bar->addWidget(progress);
    bar->addWidget(progress_text);
    bar->addWidget(stop_button);
    bar->addWidget(result_summary);
    bar->addStretch(1);
    save_reason = new reason_line(right);
    save_reason->setObjectName("save_reason");
    save_reason->keep_on_one_line();
    bar->addWidget(save_reason);
    bar->addWidget(save_name);
    bar->addWidget(save_button);
    right_layout->addLayout(bar);
    owned_list = new owned_state(this);
    goal_list = new goal_state(this);
    right_tabs = new QTabWidget(right);
    right_tabs->setObjectName("right_tabs");
    results = new results_view(exclusions, owned_list, goal_list, right_tabs);
    results->setObjectName("results");
    connect(results, &results_view::search_again_requested, form, &search_form::request_search);
    right_tabs->addTab(results, qtTrId("tab.sets"));
    extra_page = new extra_skills_page(right_tabs);
    extra_page->setObjectName("extra_skills_page");
    right_tabs->addTab(extra_page, QString());
    show_extra_count();
    connect(extra_page, &extra_skills_page::combination_chosen, this, [this](const std::vector<std::string>& combination) {
        if (!session.busy()) {
            form->add_skills(combination);
        }
    });
    connect(extra_page, &extra_skills_page::next_round_requested, this, [this](const std::vector<std::string>& combination) {
        if (const user_data::combination_book* book = session.get_book()) {
            start_next_round(book->next_round(combination));
        }
    });
    connect(extra_page, &extra_skills_page::next_round_for_all_requested, this, [this] {
        if (std::optional<std::vector<std::vector<std::string>>> round = session.begin_round_for_all()) {
            start_next_round(std::move(*round));
        }
    });
    leave_out = new leave_out_page(exclusions, right_tabs);
    leave_out->setObjectName("leave_out_page");
    right_tabs->addTab(leave_out, QString());
    owned = new owned_page(owned_list, right_tabs);
    owned->setObjectName("owned_page");
    // the sex of a read save locks the form, without one the form tells Owned which armor the hunter wears
    connect(owned_list, &owned_state::changed, form, [this] {
        form->set_hunter_sex(owned_list->get().get_sex());
        form->set_reach_known(owned_list->get().get_progress().has_value());
    });
    connect(form, &search_form::changed, owned, [this] { owned->set_form_sex(form->sex()); });
    right_tabs->addTab(owned, qtTrId("tab.owned"));
    reference = new reference_page(right_tabs);
    reference->setObjectName("reference_page");
    connect(owned_list, &owned_state::changed, reference, [this] {
        const std::optional<user_data::hunter_progress>& progress = owned_list->get().get_progress();
        reference->set_cleared(progress ? progress->get_cleared() : std::set<int>());
    });
    const auto* opener = new reference_opener(this, reference, [this](const shown_thing& thing) { return reference->knows(thing); });
    connect(opener, &reference_opener::requested, this, [this](const shown_thing& thing) {
        // first the thing, a page shown empty would open one of its own
        reference->open(thing);
        right_tabs->setCurrentWidget(reference);
    });
    search_list = new saved_search_state(this);
    saved = new saved_page(goal_list, owned_list, search_list, right_tabs);
    saved->setObjectName("saved_page");
    right_tabs->addTab(saved, qtTrId("tab.saved"));
    right_tabs->addTab(reference, qtTrId("tab.reference"));
    saved_searches = saved->searches_list();
    connect(saved_searches, &saved_searches_page::open_requested, this, &main_window::ask_to_open);
    open_question = new QMessageBox(this);
    open_question->setObjectName("open_question");
    open_question->setWindowTitle(qtTrId("window.title"));
    open_question->setIcon(QMessageBox::Question);
    QPushButton* confirm_open = open_question->addButton(qtTrId("saved.open"), QMessageBox::AcceptRole);
    open_question->addButton(QMessageBox::Cancel);
    connect(open_question, &QMessageBox::buttonClicked, this, [this, confirm_open](const QAbstractButton* button) {
        if (button == confirm_open) {
            open_saved(asked_id);
        }
    });
    right_layout->addWidget(right_tabs, 1);
    const auto show_leave_out_count = [this] {
        std::size_t count = 0;
        for (const exclusion_kind kind : {exclusion_kind::piece, exclusion_kind::decoration, exclusion_kind::material}) {
            count += exclusions->names(kind).size();
        }
        right_tabs->setTabText(right_tabs->indexOf(leave_out), qtTrId("tab.leave-out-count").arg(count));
    };
    connect(exclusions, &exclusion_list::changed, this, show_leave_out_count);
    show_leave_out_count();
    connect(form, &search_form::leave_out_requested, this, [this] { right_tabs->setCurrentWidget(leave_out); });

    splitter->addWidget(form_scroll);
    splitter->addWidget(right);
    splitter->setStretchFactor(0, 0);
    splitter->setStretchFactor(1, 1);
    // fit_left_part makes it as wide as a tree of one group needs in the font of the window
    splitter->setSizes({600, 680});
    layout->addWidget(splitter, 1);
    build_fights(search_page);
    pages->addWidget(search_page);

    live_timer = new QTimer(this);
    live_timer->setInterval(250);
    connect(live_timer, &QTimer::timeout, this, &main_window::show_live_results);
    connect(live_timer, &QTimer::timeout, this, &main_window::show_extra_progress);
}

void main_window::build_fights(QWidget* page) {
    fights_grid = new fight_grid(page);
    fights_grid->setObjectName("fight_grid");
    fights_grid->hide();
    fights_strip = new fight_strip(page);
    fights_strip->setObjectName("fight_strip");
    page->layout()->addWidget(fights_grid);
    page->layout()->addWidget(fights_strip);
    connect(fights_grid, &fight_grid::clicked, &fighter, &fight_control::move_to_front);
    connect(fights_strip, &fight_strip::details_toggled, this, &main_window::show_fights);
    connect(fights_strip, &fight_strip::pause_requested, &fighter, &fight_control::pause);
    connect(fights_strip, &fight_strip::resume_requested, &fighter, &fight_control::resume);
    connect(fights_strip, &fight_strip::retry_requested, &fighter, &fight_control::retry);
    connect(fights_strip, &fight_strip::iso_requested, this, [this] {
        if (const QString chosen = chosen_iso(); !chosen.isEmpty()) {
            use_iso(chosen);
        }
    });
}

void main_window::show_fights() {
    const fight_view view = fighter.view();
    const user_data::hunted_monster& hunted = owned_list->get_monster()->get();
    owned_list->get_monster()->set_fight_line(hunted.get_name() ? waiting_line(view, *hunted.get_name()) : QString());
    if (monsters != nullptr) {
        fights_strip->show_view(view, card_parts::monster_icon(*icons, monsters->named(view.monster).get_icon()));
        fights_grid->show_view(*monsters, view);
    }
    fights_grid->setVisible(fights_strip->wants_details());
}

void main_window::build_menus() {
    QMenu* file = menuBar()->addMenu(qtTrId("menu.file"));
    action_import_again = file->addAction(qtTrId("import.again"), this, &main_window::import_again);
    action_import_again->setObjectName("action_import_again");
    action_import_again->setIcon(QIcon::fromTheme("document-import"));
    action_import_other = file->addAction(qtTrId("import.from-another"), this, &main_window::choose_and_import);
    action_import_other->setObjectName("action_import_other");
    action_import_other->setIcon(QIcon::fromTheme("document-import"));
    file->addSeparator();
    QAction* quit = file->addAction(qtTrId("menu.quit"), this, &QWidget::close);
    quit->setShortcut(QKeySequence::Quit);
    quit->setIcon(QIcon::fromTheme("application-exit"));
    QMenu* help = menuBar()->addMenu(qtTrId("menu.help"));
    help->addAction(qtTrId("about.title"), this, &main_window::show_about)->setIcon(QIcon::fromTheme("help-about"));
}

void main_window::check_user_data() {
    const QString folder = to_qstring(files.get_user_data().parent_path());
#ifdef Q_OS_WIN
    // without it Qt does not look at the rights of a folder
    const QNtfsPermissionCheckGuard rights;
#endif
    if (!QFileInfo(folder).isWritable()) {
        user_data_problem = notices::notice_text(qtTrId("notice.cannot-save-here").toStdString(), folder.toStdString());
        return;
    }
    try {
        // creates the file on the first run and brings an older one up to date
        (void) user_data::user_file::open(files.get_user_data());
    }
    catch (const std::exception& error) {
        user_data_problem = notices::text_of(error, notices::notice_subject::saved_data);
    }
}

void main_window::show_state(const bool reload) {
    const game_data_status::game_data_summary summary = game_data_status::inspect(files.get_game_data());
    // a problem of the user file stays for the whole run, other errors of it stay until their source tries again
    if (user_data_problem) {
        welcome_data_notice->show_notice(notice_kind::error, *user_data_problem);
        data_notice->show_notice(notice_kind::error, *user_data_problem);
    }
    if (summary.get_state() == game_data_status::game_data_state::missing || summary.get_state() == game_data_status::game_data_state::unreadable) {
        // a failed import tells why it failed, damaged game data says so
        if (import_problem) {
            welcome_notice->show_notice(notice_kind::error, *import_problem);
        }
        else if (summary.get_state() == game_data_status::game_data_state::unreadable) {
            welcome_notice->show_notice(notice_kind::error, notices::text_of(summary.get_problem().value()), qtTrId("import.again"));
        }
        else {
            welcome_notice->clear();
        }
        pages->setCurrentWidget(welcome_page);
        // no search is shown, the window has its plain name
        show_whole_name(save_name, {});
        game.reset();
        fighter.clear();
        icons = game_icons::none();
        owned->set_game(nullptr, icons);
        reference->set_game(nullptr, icons, {});
        tips->set_game(nullptr, icons);
        form->set_game(nullptr, icons, owned_list);
        set_saved_game();
        update_actions();
        return;
    }
    const bool ready = summary.get_state() == game_data_status::game_data_state::ready;
    std::optional<notices::notice_text> game_problem;
    bool loaded = false;
    if (!ready) {
        game_problem = notices::just(qtTrId("notice.other-version"));
        game.reset();
        forget_extra();
    }
    else if (game == nullptr || reload) {
        try {
            game = std::make_shared<const user_data::loaded_game>(user_data::loaded_game::load(files.get_game_data()));
            icons = std::make_shared<const game_icons>(game->get_icons());
            monsters = game->get_monster_list();
            owned_list->get_monster()->set_monsters(monsters);
            fights_grid->set_monsters(*monsters, icons);
            loaded = true;
            forget_extra();
            // other game data may know other names
            session.forget_opened();
            const user_data::form_choices choices = user_data::choices_of(*game);
            // the new game data fills the form from the current search, so a change still waiting goes there first
            write_waiting_change();
            // the form is the player's once it is filled, also when filling throws
            filling_form = true;
            const auto filled = qScopeGuard([this] { filling_form = false; });
            form->set_choices(choices);
            leave_out->set_choices(choices);
            fill_current(choices);
            // the search the window filled in is where the history starts
            form->clear_history();
        }
        catch (const std::exception& error) {
            game.reset();
            game_problem = notices::text_of(error, notices::notice_subject::game_data);
        }
    }
    if (game == nullptr) {
        icons = game_icons::none();
        fighter.clear();
    }
    else if (loaded) {
        fighter.set_game(monsters, files.get_game_data());
    }
    const auto drawn_skills = std::make_shared<const skill_icons>(game.get(), icons);
    form->set_skill_icons(drawn_skills);
    extra_page->set_skill_icons(drawn_skills);
    owned->set_game(game, icons);
    reference->set_game(game, icons, files.get_game_data());
    results->set_icons(icons);
    extra_page->set_icons(icons);
    leave_out->set_game(game, icons);
    tips->set_game(game, icons);
    form->set_game(game, icons, owned_list);
    set_saved_game();
    if (game_problem && import_problem) {
        // the old game data cannot be used, the import that failed says why
        game_notice->show_notice(notice_kind::error, *import_problem, qtTrId("import.again"));
    }
    else if (game_problem) {
        game_notice->show_notice(notice_kind::error, *game_problem, qtTrId("import.again"));
    }
    else if (import_problem) {
        const notices::notice_text kept(import_problem->get_sentence() + " " + qtTrId("notice.old-data-in-use").toStdString(), import_problem->get_details());
        game_notice->show_notice(notice_kind::warning, kept, qtTrId("import.again"));
    }
    else {
        game_notice->clear();
    }
    pages->setCurrentWidget(search_page);
    update_actions();
    fit_left_part();
}

void main_window::fit_left_part() {
    if (left_part_set || game == nullptr || !search_page->isVisible()) {
        return;
    }
    left_part_set = true;
    const QList<int> sizes = main_splitter->sizes();
    const int left = sizes.at(0) + form->width_short_of_one_group();
    main_splitter->setSizes({left, std::max(sizes.at(0) + sizes.at(1) - left, 0)});
}

void main_window::showEvent(QShowEvent* event) {
    QMainWindow::showEvent(event);
    fit_left_part();
}

void main_window::forget_extra() {
    session.forget_extra();
    extra_page->clear();
    show_extra_count();
}

void main_window::forget_extra_of_other(const user_data::search_conditions& conditions) {
    if (session.has_extra_of_other(conditions)) {
        forget_extra();
    }
}

void main_window::tell_data_problem(const std::exception& failure, const notices::file_use use) {
    current_failed = false;
    data_notice->show_notice(notice_kind::error, notices::text_of(failure, notices::notice_subject::saved_data, use));
}

void main_window::tell_broken_texts() {
    if (user_data_problem) {
        return;
    }
    const notices::notice_text broken = notices::just(qtTrId("texts.cannot-read").arg(window_texts::FILE_NAME));
    welcome_data_notice->show_notice(notice_kind::warning, broken);
    data_notice->show_notice(notice_kind::warning, broken);
}

void main_window::update_actions() {
    const bool idle = session.idle();
    action_import_again->setEnabled(idle);
    action_import_other->setEnabled(idle);
    for (notice_bar* bar : {welcome_notice, game_notice}) {
        bar->set_action_enabled(idle);
    }
    form->setEnabled(!session.busy() && game != nullptr);
    exclusions->set_locked(session.busy() || game == nullptr);
    fights_strip->set_import_enabled(idle);
    extra_page->set_adding_enabled(!session.busy());
    extra_page->update_round_buttons(session.get_book(), idle && game != nullptr);
    save_button->setEnabled(session.can_save());
    saved_searches->set_open_enabled(idle && game != nullptr);
}

void main_window::fill_current(const user_data::form_choices& choices) {
    std::optional<user_data::search_conditions> current;
    if (!user_data_problem) {
        try {
            current = user_data::current_search::open(files.get_user_data()).load_current();
        }
        catch (const std::exception& error) {
            tell_data_problem(error, notices::file_use::read);
        }
    }
    if (!current.has_value()) {
        exclusions->replace(exclusion_kind::piece, choices.get_default_excluded_pieces());
        return;
    }
    const std::vector<user_data::missing_name> missing = form->set_conditions(current.value());
    if (!missing.empty()) {
        results->show_missing(missing);
    }
    // the sets shown before are gone, so is what saves them
    session.forget_shown();
    result_summary->clear();
    right_tabs->setTabText(right_tabs->indexOf(results), qtTrId("tab.sets"));
    show_whole_name(save_name, {});
    results->show_search_again();
}

main_window::~main_window() {
    // an import that was writing already has finished, its ISO is remembered although the event loop is over
    runner.stop();
    runner.wait();
    QCoreApplication::sendPostedEvents(&runner, QEvent::MetaCall);
    write_waiting_change();
}

void main_window::write_waiting_change() {
    if (save_timer->isActive()) {
        save_current(form->conditions());
    }
}

void main_window::save_current(const user_data::search_conditions& conditions) {
    // a direct write replaces the one waiting
    save_timer->stop();
    if (filling_form || game == nullptr || user_data_problem) {
        return;
    }
    try {
        user_data::current_search store = user_data::current_search::open(files.get_user_data());
        store.save_current(conditions);
        if (current_failed) {
            data_notice->clear();
            current_failed = false;
        }
    }
    catch (const std::exception& error) {
        tell_data_problem(error, notices::file_use::write);
        current_failed = true;
    }
}

QString main_window::chosen_iso() {
    const QString remembered = iso_file::from(settings).get_path();
    return QFileDialog::getOpenFileName(this, qtTrId("import.choose-title"), remembered.isEmpty() ? QString() : QFileInfo(remembered).absolutePath(),
                                        qtTrId("import.iso-images") + " (*.iso *.ISO)");
}

void main_window::choose_and_import() {
    if (const QString chosen = chosen_iso(); !chosen.isEmpty()) {
        start_import(chosen);
    }
}

void main_window::use_iso(const QString& path) {
    const iso_file found = iso_file::of(path);
    if (!found.has_content_of(iso_file::from(settings))) {
        start_import(path);
        return;
    }
    found.remember(settings);
    fighter.use_iso(found);
}

void main_window::import_again() {
    const QString remembered = iso_file::from(settings).get_path();
    if (!remembered.isEmpty() && QFileInfo::exists(remembered)) {
        start_import(remembered);
    }
    else {
        choose_and_import();
    }
}

void main_window::start_import(const QString& iso) {
    if (!session.idle()) {
        return;
    }
    session.begin_import();
    importing_iso = iso_file::of(iso);
    action_import_again->setEnabled(false);
    action_import_other->setEnabled(false);
    saved_searches->set_open_enabled(false);
    import_message->setText(qtTrId("import.starting").arg(iso));
    pages->setCurrentWidget(importing_page);
    // the game data file must be free, the threads of the fights may need a while to stop
    import_waits = true;
    fighter.suspend([this, iso] {
        import_waits = false;
        runner.start(to_path(iso), files.get_game_data());
    });
}

void main_window::end_import() {
    session.finish_import();
    action_import_again->setEnabled(true);
    action_import_other->setEnabled(true);
}

void main_window::import_stopped() {
    end_import();
    show_state();
    fighter.go_on();
}

void main_window::import_finished(const std::optional<notices::notice_text>& error) {
    end_import();
    import_problem = error;
    if (error) {
        // the earlier game data, if any, is still in place
        show_state();
        fighter.go_on();
    }
    else {
        importing_iso->remember(settings);
        settings.setValue(FINISHED_AT, QDateTime::currentDateTimeUtc().toString(Qt::ISODate));
        settings.sync();
        show_state(true);
    }
}

user_data::search_conditions main_window::effective(const user_data::search_conditions& conditions) const {
    if (!conditions.is_only_reachable() || game == nullptr || !owned_list->get().get_progress().has_value()) {
        return conditions;
    }
    const user_data::out_of_reach out =
        user_data::find_out_of_reach(*game, owned_list->get(), conditions.is_male() ? search_logic::hunter_sex::male : search_logic::hunter_sex::female);
    return conditions.with_left_out(out.get_pieces(), out.get_decorations());
}

void main_window::start_search(const user_data::search_conditions& conditions) {
    if (!session.can_start(game != nullptr)) {
        return;
    }
    if (form->conditions() != conditions) {
        const QScopedValueRollback quiet(filling_form, true);
        (void) form->set_conditions(conditions);
    }
    const user_data::search_conditions searched = effective(conditions);
    forget_extra_of_other(searched);
    session.begin_search(conditions);
    shown_game = game;
    shown_icons = icons;
    run_notice->clear();
    save_current(conditions);
    show_whole_name(save_name, QString::fromStdString(conditions.suggested_name()));
    save_name->setCursorPosition(0);
    progress->setRange(0, 0);
    progress->show();
    stop_button->setEnabled(true);
    stop_button->show();
    results->show_sets({}, {}, {}, shown_game, shown_icons, conditions);
    results->set_state_text(qtTrId("search.searching"));
    result_summary->clear();
    right_tabs->setTabText(right_tabs->indexOf(results), qtTrId("tab.sets"));
    right_tabs->setCurrentWidget(results);
    save_name->show();
    save_button->show();
    save_reason->clear();
    search_time.start();
    update_actions();
    searcher.start(game, searched);
    live_timer->start();
}

void main_window::show_live_results() {
    const user_data::live_results* live = searcher.live();
    if (live == nullptr || !session.is_searching()) {
        return;
    }
    tell_branches(live->branch_count_told());
    const auto [done, count] = live->progress();
    show_progress(done, count);
    const std::vector<data_structures::armor_set> best = live->snapshot();
    if (session.take_live(best)) {
        results->show_sets(session.get_shown_sets(), {}, {}, shown_game, shown_icons, *session.get_shown_conditions(), true);
    }
}

void main_window::search_finished(const std::shared_ptr<const search_logic::search_result>& result) {
    session.finish_search(result);
    live_timer->stop();
    hide_progress();
    stop_button->hide();
    if (result == nullptr) {
        run_notice->show_notice(notice_kind::error, searcher.error());
        // the sets found before the error stay, no longer live
        results->show_sets(session.get_shown_sets(), {}, {}, shown_game, shown_icons, *session.get_shown_conditions());
        results->set_state_text("");
        tell_not_saved();
    }
    else {
        if (const user_data::live_results* live = searcher.live()) {
            tell_branches(live->branch_count_told());
        }
        results->show_result(result, shown_game, shown_icons, *session.get_shown_conditions());
        results->set_state_text(!result->is_complete() ? qtTrId("search.stopped") : QString());
        if (result->is_complete() && result->get_sets().empty()) {
            results->show_no_sets(shown_limits());
        }
        result_summary->setText(qtTrId("results.summary").arg(result->get_sets().size()).arg(QLocale().toString(search_time.elapsed() / 1000.0, 'f', 1)));
        if (!result->is_complete()) {
            tell_not_saved();
        }
        right_tabs->setTabText(right_tabs->indexOf(results), qtTrId("tab.sets-count").arg(result->get_sets().size()));
    }
    update_actions();
}

void main_window::tell_not_saved() {
    // the reason takes the place of the name, a line of its own would move the tabs
    save_name->hide();
    save_reason->show_reason(notices::just(qtTrId("search.only-finished-saved")), notice_kind::info);
}

QString main_window::shown_limits() const {
    return limits_line(*session.get_shown_conditions(), leave_out->get_default_pieces());
}

void main_window::start_extra(const user_data::search_conditions& conditions) {
    if (!session.can_start(game != nullptr)) {
        return;
    }
    if (form->conditions() != conditions) {
        const QScopedValueRollback quiet(filling_form, true);
        (void) form->set_conditions(conditions);
    }
    // the later rounds and the sets of the rows search in the same gear, whatever Owned holds by then
    const user_data::search_conditions searched = effective(conditions);
    session.begin_extra(searched, user_data::book_for(searched, *game));
    run_notice->clear();
    save_current(conditions);
    extra_page->show_running(user_data::condition_text(conditions.get_condition()));
    extra_page->set_levels(session.get_book()->levels());
    extra_page->set_cards(card_context(game, icons, searched, exclusions, owned_list, goal_list));
    begin_extra_run();
    extras.start(game, searched);
}

void main_window::start_next_round(std::vector<std::vector<std::string>> candidates) {
    if (!session.can_extend(game != nullptr)) {
        return;
    }
    session.begin_next_round();
    run_notice->clear();
    extra_page->begin_round();
    begin_extra_run();
    extras.start_round(game, session.get_extra_conditions().value(), std::move(candidates));
}

void main_window::begin_extra_run() {
    progress->setRange(0, 0);
    progress->show();
    stop_button->setEnabled(true);
    stop_button->show();
    show_extra_count();
    right_tabs->setCurrentWidget(extra_page);
    search_time.start();
    update_actions();
    live_timer->start();
}

void main_window::show_extra_progress() {
    const user_data::extra_progress* running = extras.progress();
    if (running == nullptr || !session.is_extra_searching()) {
        return;
    }
    tell_branches(running->branch_count_told());
    const auto [done, count] = running->progress();
    show_progress(done, count);
    if (count > 0) {
        // the round names its branches before it counts its candidates
        extra_page->set_branch_names(running->branch_names());
    }
    if (const std::optional<int> base = running->base_defence()) {
        extra_page->set_base_defence(*base);
    }
    extra_page->show_found(running->snapshot());
    show_extra_count();
}

void main_window::show_progress(const std::size_t done, const std::size_t count) {
    if (count > 0) {
        progress->setRange(0, static_cast<int>(count));
        progress->setValue(static_cast<int>(done));
    }
    progress_text->setText(progress_line(done, count, std::chrono::milliseconds(search_time.elapsed())));
    progress_text->show();
}

void main_window::hide_progress() {
    progress->hide();
    progress_text->hide();
}

void main_window::tell_branches(const std::size_t count) {
    if (session.tell_branches(count)) {
        run_notice->show_notice(notice_kind::info, notices::just(qtTrId("search.many-combinations").arg(count)));
    }
}

void main_window::extra_finished(const std::shared_ptr<const user_data::extra_result>& result) {
    // what the round searched to the end is known, also when it was stopped or failed
    session.finish_extra(extras.progress(), result.get());
    live_timer->stop();
    hide_progress();
    stop_button->hide();
    const user_data::extra_progress* done = extras.progress();
    if (done != nullptr) {
        extra_page->set_branch_names(done->branch_names());
    }
    if (result == nullptr) {
        run_notice->show_notice(notice_kind::error, extras.error());
        extra_page->show_failed(done != nullptr ? done->snapshot() : std::vector<user_data::extra_combination>());
    }
    else {
        if (done != nullptr) {
            tell_branches(done->branch_count_told());
        }
        extra_page->show_finished(*result, search_time.elapsed() / 1000.0);
    }
    show_extra_count();
    update_actions();
}

void main_window::show_extra_count() {
    const std::optional<std::size_t> count = extra_page->found_count();
    right_tabs->setTabText(right_tabs->indexOf(extra_page), count.has_value() ? qtTrId("tab.extra-skills-count").arg(*count) : qtTrId("tab.extra-skills"));
}

void main_window::save_search() {
    if (session.busy() || shown_game == nullptr || !session.get_shown_conditions().has_value()) {
        return;
    }
    // the player tries again, the error of the last try is over
    if (!user_data_problem) {
        data_notice->clear();
    }
    std::vector<user_data::saved_set> sets;
    for_each_shown([this, &sets](const data_structures::armor_set& set) { sets.push_back(user_data::saved_set_of(set, shown_game->get_data())); });
    const QString name = save_name->text().trimmed();
    if (search_list->save(name.isEmpty() ? session.get_shown_conditions()->suggested_name() : name.toStdString(), *session.get_shown_conditions(), sets).has_value()) {
        session.saved();
    }
    // without a user file its problem is already shown
    else if (search_list->has_file()) {
        current_failed = false;
        data_notice->show_notice(notice_kind::error, search_list->last_error());
    }
    update_actions();
}

void main_window::open_saved(const int id) {
    if (!session.can_start(game != nullptr)) {
        return;
    }
    // the player tries again, the error of the last try is over
    if (!user_data_problem) {
        data_notice->clear();
    }
    try {
        const std::optional<user_data::saved_search> saved = user_data::saved_searches::open(files.get_user_data()).load(id);
        if (!saved.has_value()) {
            return;
        }
        const user_data::resolved_search resolved = user_data::resolve(saved.value(), game->get_data(), game->get_recipes(), game->get_weapons());
        std::vector<user_data::missing_name> missing = resolved.get_missing();
        {
            const QScopedValueRollback quiet(filling_form, true);
            for (const user_data::missing_name& name : form->set_conditions(saved->get_conditions())) {
                if (!std::ranges::contains(missing, name)) {
                    missing.push_back(name);
                }
            }
        }
        shown_game = game;
        shown_icons = icons;
        forget_extra_of_other(effective(saved->get_conditions()));
        run_notice->clear();
        if (saved->get_conditions().is_only_reachable() && !form->conditions().is_only_reachable()) {
            run_notice->show_notice(notice_kind::warning, notices::just(qtTrId("saved.read-the-save")));
        }
        session.show_opened(saved->get_conditions(), resolved.get_sets());
        results->show_sets(session.get_shown_sets(), saved->get_sets(), missing, shown_game, shown_icons, saved->get_conditions());
        results->set_state_text("");
        if (session.get_shown_sets().empty()) {
            results->show_no_sets(shown_limits());
        }
        result_summary->setText(qtTrId("results.saved-summary").arg(session.get_shown_sets().size()).arg(local_time(saved->get_saved_at())));
        show_whole_name(save_name, QString::fromStdString(saved->get_name()));
        save_name->setCursorPosition(0);
        // the opened search becomes the current one, with the filter as the form shows it
        save_current(highest_thresholds(saved->get_conditions(), game->get_data()).with_only_reachable(form->conditions().is_only_reachable()));
        save_name->show();
        save_button->show();
        save_reason->clear();
        right_tabs->setCurrentWidget(results);
        // the hunter, the limits and the sets changed too, the history would undo only a part
        form->clear_history();
        session.remember_opened(form->conditions());
    }
    catch (const std::exception& error) {
        tell_data_problem(error, notices::file_use::read);
    }
    update_actions();
}

void main_window::ask_to_open(const int id) {
    if (!session.can_start(game != nullptr)) {
        return;
    }
    const user_data::search_conditions typed = form->conditions();
    const std::vector<user_data::search_summary>& listed = search_list->get();
    // switched off skills count too, they are part of the tree Open replaces
    const bool kept = user_data::leaf_names(form->conditions().get_condition()).empty() || session.is_opened_form(typed) || std::ranges::any_of(listed, [this, &typed](const user_data::search_summary& summary) {
        return form->as_filled(summary.get_conditions()) == typed;
    });
    const auto asked = std::ranges::find(listed, id, &user_data::search_summary::get_id);
    if (kept || asked == listed.end()) {
        open_saved(id);
        return;
    }
    asked_id = id;
    open_question->setText(qtTrId("saved.replace-question").arg(QString::fromStdString(asked->get_name())));
    open_question->open();
}

QString main_window::about_text() const {
    QString text = qtTrId("about.program").arg(QCoreApplication::applicationVersion()) + "\n\n" + qtTrId("about.text");
    const game_data_status::game_data_summary summary = game_data_status::inspect(files.get_game_data());
    if (summary.get_state() != game_data_status::game_data_state::ready) {
        return text;
    }
    const QString iso_path = iso_file::from(settings).get_path();
    const QDateTime finished = QDateTime::fromString(settings.value(FINISHED_AT).toString(), Qt::ISODate);
    text += "\n\n" + qtTrId("about.game-data").arg(summary.get_armor_pieces()).arg(summary.get_decorations()).arg(summary.get_weapons()).arg(summary.get_skills());
    text += "\n" + qtTrId("about.iso").arg(iso_path.isEmpty() ? u"–"_s : iso_path);
    text += "\n" + qtTrId("about.imported").arg(finished.isValid() ? QLocale().toString(finished.toLocalTime(), QLocale::ShortFormat) : u"–"_s);
    return text;
}

void main_window::show_about() {
    QMessageBox::about(this, qtTrId("about.title"), about_text());
}

bool main_window::event(QEvent* event) {
    const bool handled = QMainWindow::event(event);
    // only the window hears of a new application palette, and a style sheet keeps its colours
    if (event->type() == QEvent::ApplicationPaletteChange) {
        recolour_tree(this);
    }
    return handled;
}

void main_window::changeEvent(QEvent* event) {
    QMainWindow::changeEvent(event);
    if (event->type() == QEvent::ActivationChange && isActiveWindow()) {
        owned->check_save();
    }
}

void main_window::closeEvent(QCloseEvent* event) {
    // the window closes at once, Qt ends the program only for a visible window; the runners wait for the stopped worker when they go
    if (import_waits) {
        import_waits = false;
        import_stopped();
    }
    else if (session.is_importing()) {
        runner.stop();
    }
    if (session.is_searching()) {
        searcher.stop();
    }
    if (session.is_extra_searching()) {
        extras.stop();
    }
    settings.setValue(WINDOW_GEOMETRY, saveGeometry());
    // not before the left part has its width, or the next start would take the default for the player's
    if (left_part_set) {
        settings.setValue(WINDOW_SPLITTER, main_splitter->saveState());
    }
    settings.setValue(SKILLS_SPLITTER, form->skills_layout());
    settings.sync();
    event->accept();
}

QString main_window::current_page() const {
    if (pages->currentWidget() == importing_page) {
        return "importing";
    }
    return pages->currentWidget() == search_page ? "search" : "welcome";
}

void main_window::for_each_shown(const std::function_ref<void(const data_structures::armor_set&)> use) const {
    if (session.get_shown_result() != nullptr) {
        for (const data_structures::armor_set& set : session.get_shown_result()->get_sets()) {
            use(set);
        }
        return;
    }
    for (const std::optional<data_structures::armor_set>& set : session.get_shown_sets()) {
        if (set.has_value()) {
            use(set.value());
        }
    }
}

std::vector<std::string> main_window::result_texts() const {
    std::vector<std::string> texts;
    for_each_shown([this, &texts](const data_structures::armor_set& set) { texts.push_back(set.to_string(shown_game->get_decoration_lookup())); });
    return texts;
}
