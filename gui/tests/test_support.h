//
// Helpers the window tests share: finding children, the reference searches, pictures and the owned page.
//

#ifndef SETSMITH_GUI_TEST_SUPPORT_H
#define SETSMITH_GUI_TEST_SUPPORT_H

#include <algorithm>
#include <cmath>
#include <ctime>
#include <map>
#include <optional>
#include <set>
#include <utility>
#include <QAction>
#include <QApplication>
#include <QPainter>
#include <QPainterPath>
#include <QCloseEvent>
#include <QCheckBox>
#include <QComboBox>
#include <QCursor>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFrame>
#include <QGridLayout>
#include <QHeaderView>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QTreeView>
#include <QRadioButton>
#include <QScrollArea>
#include <QScopeGuard>
#include <QScrollBar>
#include <QSignalSpy>
#include <QSet>
#include <QStyleFactory>
#include <QStyleOptionButton>
#include <QSpinBox>
#include <QSplitter>
#include <QStyle>
#include <QStyleOptionViewItem>
#include <QTabWidget>
#include <QDir>
#include <QIcon>
#include <QPixmap>
#include <QElapsedTimer>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QScreen>
#include <QTimer>
#include <QPointer>
#include <QProcess>
#include <QProgressBar>
#include <QStatusBar>
#include <QFileInfo>
#include <QFile>
#include <QLabel>
#include <QLocale>
#include <QRegularExpression>
#include <QListView>
#include <QSettings>
#include <QTemporaryDir>
#include <QTest>
#include <QTextEdit>
#include <QToolButton>
#include <QToolTip>
#include <QTreeWidget>
#include <QUndoStack>
#include <QWidgetAction>
#include <QVBoxLayout>
#include <QWheelEvent>
#include "app_files.h"
#include "damage/damage_parts.h"
#include "damage_tip.h"
#include "damage_words.h"
#include "thing_tip.h"
#include "plain_tip.h"
#include "window_tips.h"
#include "shown_gear.h"
#include "card_colours.h"
#include "card_column.h"
#include "card_parts.h"
#include "colour_refresh.h"
#include "condition_diagram.h"
#include "contrast_style.h"
#include "empty_state.h"
#include "flow_layout.h"
#include "have_label.h"
#include "history_button.h"
#include "history_buttons.h"
#include "notice_bar.h"
#include "notice_colours.h"
#include "reason_line.h"
#include "recolourable.h"
#include "tinted_label.h"
#include "snapshot_command.h"
#include "cost_section.h"
#include "cost_table.h"
#include "diagram_layout.h"
#include "common/sqlite_database.h"
#include "import_runner.h"
#include "common/sqlite_statement.h"
#include "data_structures/exclusions.h"
#include "game_icons.h"
#include "goal_state.h"
#include "icons.h"
#include "slot_row.h"
#include "spread.h"
#include "zone_map.h"
#include "rarity_colors.h"
#include "ratio_label.h"
#include "main_window.h"
#include "name_picker.h"
#include "results_view.h"
#include "saved_search_state.h"
#include "saved_searches_page.h"
#include "background_run.h"
#include "card_set.h"
#include "checked_list.h"
#include "exclusion_kind.h"
#include "exclusion_list.h"
#include "exclusion_picker.h"
#include "extra_row_delegate.h"
#include "extra_runner.h"
#include "extra_skills_page.h"
#include "skill_icons.h"
#include "found_card.h"
#include "goal_card.h"
#include "leave_out_page.h"
#include "missing_card.h"
#include "monster_state.h"
#include "owned_model.h"
#include "owned_page.h"
#include "weapon_section.h"
#include "owned_state.h"
#include "link_table.h"
#include "card_grid.h"
#include "info_card.h"
#include "meal_chart.h"
#include "felyne_looks.h"
#include "reference_list_model.h"
#include "reference_link.h"
#include "reference_opener.h"
#include "reference_page.h"
#include "reference_row_delegate.h"
#include "reference_panel.h"
#include "reference_thing.h"
#include "saved_sets_page.h"
#include "search_card.h"
#include "search_form.h"
#include "search_runner.h"
#include "set_body.h"
#include "set_card.h"
#include "sharpness_bar.h"
#include "song_tip.h"
#include "target_mark.h"
#include "song_words.h"
#include "note_drawing.h"
#include "notes_label.h"
#include "sharpness_drawing.h"
#include "weapon_dialog.h"
#include "weapon_family.h"
#include "weapon_facts.h"
#include "weapon_table_model.h"
#include "weapon_tree_view.h"
#include "window_texts.h"
#include "search_session/decoration_placement.h"
#include "search_session/goal_progress.h"
#include "search_session/live_results.h"
#include "search_session/run_search.h"
#include "search_session/set_overview.h"
#include "search_session/weapon_damage.h"
#include "user_data/chosen_monster.h"
#include "search_session/set_costing.h"
#include "search_session/weapon_choice.h"
#include "search_session/weapon_in_set.h"
#include "search_session/weapon_tree_layout.h"
#include "user_data/weapon_paths.h"
#include "user_data/owned_weapon.h"
#include "search_logic/exclusion_filter.h"
#include "search_logic/search.h"
#include "user_data/condition_edit.h"
#include "user_data/conversion.h"
#include "user_data/goal_conversion.h"
#include "user_data/resolved_search.h"
#include "user_data/saved_search.h"
#include "user_data/current_search.h"
#include "user_data/goal_records.h"
#include "user_data/owned_records.h"
#include "user_data/saved_searches.h"
#include "user_data/user_file.h"
#include "save_game/hunter_block.h"
#include "save_game/owned_from_save.h"
#include "save_game/save_unlock.h"
#include "support/made_up_game.h"
#include "support/made_up_save.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace gui_test {
#ifdef _WIN32
    // these times count in 100 ns
    inline double ms_of(const FILETIME& kernel, const FILETIME& user) {
        const auto ms = [](const FILETIME& time) { return static_cast<double>((static_cast<unsigned long long>(time.dwHighDateTime) << 32) | time.dwLowDateTime) / 1e4; };
        return ms(kernel) + ms(user);
    }
#endif

    // of this program, other busy programs do not count
    inline double processor_ms() {
#ifdef _WIN32
        // clock() of Windows is the time on the clock
        FILETIME started, ended, kernel, user;
        return GetProcessTimes(GetCurrentProcess(), &started, &ended, &kernel, &user) != 0 ? ms_of(kernel, user) : 0;
#else
        return 1000.0 * static_cast<double>(std::clock()) / CLOCKS_PER_SEC;
#endif
    }

    // of this thread alone, what the window does while other threads count
    inline double thread_ms() {
#ifdef _WIN32
        FILETIME started, ended, kernel, user;
        return GetThreadTimes(GetCurrentThread(), &started, &ended, &kernel, &user) != 0 ? ms_of(kernel, user) : 0;
#else
        timespec time{};
        clock_gettime(CLOCK_THREAD_CPUTIME_ID, &time);
        return 1000.0 * static_cast<double>(time.tv_sec) + static_cast<double>(time.tv_nsec) / 1e6;
#endif
    }

    inline QString label_text(const QWidget& window, const char* name) {
        const QLabel* label = window.findChild<QLabel*>(name);
        return label != nullptr ? label->text() : QString("<no label %1>").arg(name);
    }

    // a notice bar the window shows, nullptr when there is none or it is hidden
    inline const notice_bar* shown_notice(const QWidget& window, const char* name) {
        const notice_bar* bar = window.findChild<notice_bar*>(name);
        return bar != nullptr && !bar->isHidden() ? bar : nullptr;
    }

    // the sentence of a shown notice, empty for none
    inline QString notice_sentence(const QWidget& window, const char* name) {
        const notice_bar* bar = shown_notice(window, name);
        return bar != nullptr ? bar->findChild<QLabel*>("notice_sentence")->text() : QString();
    }

    inline QString notice_details(const QWidget& window, const char* name) {
        const notice_bar* bar = shown_notice(window, name);
        return bar != nullptr ? bar->findChild<QTextEdit*>("notice_details")->toPlainText() : QString();
    }

    // the text of the button of a shown notice, empty when it has none
    inline QString notice_action(const QWidget& window, const char* name) {
        const notice_bar* bar = shown_notice(window, name);
        const QPushButton* action = bar != nullptr ? bar->findChild<QPushButton*>("notice_action") : nullptr;
        return action != nullptr && !action->isHidden() ? action->text() : QString();
    }

    // the title of an empty state shown in place of its list, empty when the list is shown
    inline QString empty_title(const QWidget& parent, const char* name) {
        const empty_state* state = parent.findChild<empty_state*>(name);
        return state != nullptr && state->isVisibleTo(&parent) ? state->findChild<QLabel*>("empty_title")->text() : QString();
    }

    // the line under the title, empty when the state or its line is hidden
    inline QString empty_line(const QWidget& parent, const char* name) {
        const empty_state* state = parent.findChild<empty_state*>(name);
        const QLabel* line = state != nullptr ? state->findChild<QLabel*>("empty_line") : nullptr;
        return line != nullptr && line->isVisibleTo(&parent) ? line->text() : QString();
    }

    inline bool empty_icon_shown(const QWidget& parent, const char* name) {
        const empty_state* state = parent.findChild<empty_state*>(name);
        const QLabel* icon = state != nullptr ? state->findChild<QLabel*>("empty_icon") : nullptr;
        return icon != nullptr && icon->isVisibleTo(&parent);
    }

    inline QByteArray bytes_of(const QString& file) {
        QFile reading(file);
        return reading.open(QIODevice::ReadOnly) ? reading.readAll() : QByteArray();
    }

    inline int count_all(const QString& file, const std::string& table) {
        const common::sqlite_database database = common::sqlite_database::open_read_only(to_path(file));
        common::sqlite_statement query = database.prepare("SELECT COUNT(*) FROM " + table);
        return query.step() ? query.column_int(0) : -1;
    }

    // made-up names, the form needs no game data
    inline user_data::form_choices made_up_choices() {
        return {
            {{1, 10, "Attack Up (Small)", 10}, {1, 11, "Attack Up (Medium)", 15}, {2, 20, "Abnormal Sts Atk Up", 10}, {3, 30, "Focus", 10}, {4, 40, "Guts", 10}},
            {"Helm A", "Mail A"}, {"Attack Jewel", "Guts Jewel"}, {"Bone", "Iron Ore"},
            {data_structures::weapon(1, "Iron Sword", false, 100, 1, data_structures::weapon_class::great_sword),
             data_structures::weapon(2, "Hunter's Bow", true, 100, 2, data_structures::weapon_class::bow)},
            {"Mail A"}
        };
    }

    // the reference search of setsmith-search, run once for all card checks
    class reference_search {
    public:
        std::shared_ptr<const user_data::loaded_game> game;
        // made once from the game, as the window makes them
        std::shared_ptr<const game_icons> icons;
        user_data::search_conditions conditions;
        std::vector<data_structures::armor_set> sets;
    };

    inline const reference_search* reference() {
        static const std::optional<reference_search> found = []() -> std::optional<reference_search> {
            const QString database = qEnvironmentVariable("SETSMITH_DB");
            if (database.isEmpty()) {
                return std::nullopt;
            }
            auto game = std::make_shared<const user_data::loaded_game>(user_data::loaded_game::load(to_path(database)));
            const user_data::search_conditions conditions({"Guts", "Abnormal Sts Atk Up", "Focus", "Bullet Limit"}, false, true, 3, "", data_structures::exclusions(),
                                                          1000, 100);
            user_data::live_results live(100);
            const search_logic::search_result result = user_data::run_search(conditions, *game, live);
            return reference_search{game, std::make_shared<const game_icons>(game->get_icons()), conditions, result.get_sets()};
        }();
        return found.has_value() ? &found.value() : nullptr;
    }

    // the reference sets have no penalties, a blademaster after Attack Up (Large) gets 36 sets of 100 with penalties
    inline const reference_search* penalty_search() {
        static const std::optional<reference_search> found = []() -> std::optional<reference_search> {
            const reference_search* first = reference();
            if (first == nullptr) {
                return std::nullopt;
            }
            const user_data::search_conditions conditions({"Attack Up (Large)"}, true, true, 3, "", data_structures::exclusions(), 1000, 100);
            user_data::live_results live(100);
            return reference_search{first->game, first->icons, conditions, user_data::run_search(conditions, *first->game, live).get_sets()};
        }();
        return found.has_value() ? &found.value() : nullptr;
    }

    inline std::vector<std::optional<data_structures::armor_set>> optional_sets(const std::vector<data_structures::armor_set>& sets) {
        return {sets.begin(), sets.end()};
    }

    inline std::unique_ptr<found_card> card_of(const reference_search& found, const data_structures::armor_set& set, exclusion_list* exclusions) {
        return std::make_unique<found_card>(set, found.game, found.icons, found.conditions.wanted_thresholds(), "", found.conditions.is_blademaster(), found.conditions.is_male(), exclusions);
    }

    // the labels of the card with this text, on an open card the piece name or "2× Guts Jewel"
    inline QList<QLabel*> labels_reading(const QWidget& parent, const QString& text) {
        QList<QLabel*> found;
        for (QLabel* label : parent.findChildren<QLabel*>()) {
            if (label->text() == text || label->text().endsWith(QString("× ") + text)) {
                found.append(label);
            }
        }
        return found;
    }

    inline QList<QToolButton*> leave_out_buttons(const QWidget& card) {
        return card.findChildren<QToolButton*>("leave_out_piece") + card.findChildren<QToolButton*>("leave_out_decoration");
    }

    inline bool badge_shown(const set_card& card) {
        const QLabel* badge = card.findChild<QLabel*>("left_out_badge");
        return badge != nullptr && badge->isVisibleTo(&card);
    }

    inline QString decos_text(const int count) {
        return count == 1 ? QString("1 decoration") : QString("%1 decorations").arg(count);
    }

    inline bool has_label(const QWidget& parent, const QString& text) {
        return std::ranges::any_of(parent.findChildren<QLabel*>(), [&text](const QLabel* label) { return label->isVisibleTo(label->window()) && label->text() == text; });
    }

    // the pieces of the training quests, left out on the first start (task 4 of the plan)
    // setsmith-search --extra-skills finds TerrainDamageHalf and TerrainDamageNegate for these (2026-11-10)
    inline user_data::search_conditions reference_extra_conditions() {
        return {{"Guts", "Abnormal Sts Atk Up", "Focus", "Bullet Limit"}, false, true, 3, "", data_structures::exclusions(), 1000, 100};
    }

    // 136 of 145 candidates, a run of a few seconds
    inline user_data::search_conditions one_extra_threshold() {
        return {{"Attack Up (Large)"}, true, true, 0, "", data_structures::exclusions(), 1000, 100};
    }

    // few pieces and no penalty: a second round of pairs for every row takes some seconds
    inline user_data::search_conditions few_pieces_attack() {
        return {{"Attack Up (Large)"}, true, true, 0, "", data_structures::exclusions({}, {}, {}, 1, 3), 0, 100};
    }

    inline const std::vector<std::string> TRAINING_PIERCINGS = {"Blast Piercing", "Demon Edge Piercing", "Echo Piercing", "Kirin Piercing", "Piercing of Fate",
                                                         "Piercing of Mastery", "Piercing of Might", "Piercing of Pursuit", "Piercing of Rage", "Silence Piercing"};

    // an icon theme with a plain picture for each name, so that QIcon::fromTheme finds them on any machine; the theme before comes back at the end
    class test_icon_theme {
    private:
        QTemporaryDir directory;
        QString theme_before;
        QStringList paths_before;

    public:
        explicit test_icon_theme(const QStringList& names) : theme_before(QIcon::themeName()), paths_before(QIcon::themeSearchPaths()) {
            QDir(directory.path()).mkpath("test/16x16");
            QFile index(directory.filePath("test/index.theme"));
            if (!index.open(QIODevice::WriteOnly)) {
                qFatal("cannot write the test icon theme");
            }
            index.write("[Icon Theme]\nName=test\nDirectories=16x16\n\n[16x16]\nSize=16\nType=Fixed\n");
            index.close();
            QPixmap picture(16, 16);
            picture.fill(Qt::gray);
            for (const QString& name : names) {
                picture.save(directory.filePath("test/16x16/" + name + ".png"));
            }
            QIcon::setThemeSearchPaths({directory.path()});
            QIcon::setThemeName("test");
        }

        test_icon_theme(const test_icon_theme&) = delete;
        test_icon_theme& operator=(const test_icon_theme&) = delete;

        ~test_icon_theme() {
            QIcon::setThemeSearchPaths(paths_before);
            QIcon::setThemeName(theme_before);
        }
    };

    template<typename T>
    inline T* child(const QObject& parent, const char* name) {
        T* found = parent.findChild<T*>(name);
        if (found == nullptr) {
            qFatal("no child %s", name);
        }
        return found;
    }

    inline QStringList shown_names(const QListWidget* list) {
        QStringList shown;
        for (int row = 0; row < list->count(); row++) {
            if (!list->item(row)->isHidden()) {
                shown << list->item(row)->text();
            }
        }
        return shown;
    }

    // root Guts, group "Sharp" 1 of (Focus, Earplug off), disabled group (Evasion +1)
    inline user_data::condition_group sample_tree() {
        return {"", std::nullopt, true, {{"Guts"}},
                {{"Sharp", 1, true, {{"Focus"}, {"Earplug", false}}, {}}, {"", std::nullopt, false, {{"Evasion +1"}}, {}}}};
    }

    // the node of a group, or of a leaf when leaf is not negative, nullptr when the diagram has none
    inline QFrame* diagram_node(const QWidget& diagram, const QString& path, const int leaf = -1) {
        for (QFrame* frame : diagram.findChildren<QFrame*>()) {
            const bool kind = frame->objectName() == (leaf < 0 ? "diagram_group" : "diagram_leaf");
            if (kind && frame->property("path").toString() == path && (leaf < 0 || frame->property("leaf").toInt() == leaf)) {
                return frame;
            }
        }
        return nullptr;
    }

    // the last tree and selection the diagram sent
    class diagram_edits {
    public:
        std::optional<user_data::condition_group> tree;
        user_data::group_path selected;
        int count = 0;

        QString step;

        explicit diagram_edits(condition_diagram& diagram) {
            QObject::connect(&diagram, &condition_diagram::edited, &diagram,
                             [this](const user_data::condition_group& new_tree, const user_data::group_path& new_selected, const QString& new_step) {
                                 tree = new_tree;
                                 selected = new_selected;
                                 step = new_step;
                                 count++;
                             });
        }
    };

    // the combination of each row, the rows twice when one is in two rows
    inline QStringList extra_rows(const QTreeWidget* list) {
        QStringList rows;
        for (int row = 0; row < list->topLevelItemCount(); row++) {
            rows << list->topLevelItem(row)->text(0);
        }
        return rows;
    }

    inline void wait_for_extra(const main_window& window) {
        QTRY_VERIFY_WITH_TIMEOUT(child<QPushButton>(window, "stop_button")->isHidden() && child<QLabel>(window, "extra_state")->text() != "Searching"
                                 && child<QLabel>(window, "extra_state")->text() != "Stopping", 180000);
    }

    // the player's tree with a disabled threshold: Attack Up (Medium), Guts off, Sharpening 1 of three
    inline user_data::search_conditions players_conditions() {
        const user_data::condition_group tree("", std::nullopt, true, {{"Attack Up (Medium)"}, {"Guts", false}},
                                              {{"Sharpening", 1, true, {{"Sharpness +1"}, {"Sharp Sword"}, {"Sharpening Skl Inc"}}, {}}});
        return {tree, true, true, 0, "", data_structures::exclusions(), 1000, 100};
    }

    // the player's tree with the skill name of the game data that is widest in font first on the top and in the group, high enough to scroll
    inline user_data::search_conditions widest_group_conditions(const app_files& files, const QFont& font) {
        const QFontMetrics metrics(font);
        std::string widest;
        for (const std::string& name : user_data::choices_of(user_data::loaded_game::load(files.get_game_data())).get_thresholds()) {
            if (metrics.horizontalAdvance(QString::fromStdString(name)) > metrics.horizontalAdvance(QString::fromStdString(widest))) {
                widest = name;
            }
        }
        const user_data::condition_group tree("", std::nullopt, true, {{widest}, {"Guts", false}},
                                              {{"Sharpening", 1, true, {{widest}, {"Sharp Sword"}, {"Sharpening Skl Inc"}}, {}}});
        return {tree, true, true, 0, "", data_structures::exclusions(), 1000, 100};
    }

    // the +1 button of a row, which only the rows near the view have
    inline QPushButton* next_button(QTreeWidget* list, const int row) {
        if (list->itemWidget(list->topLevelItem(row), 3) == nullptr) {
            list->scrollToItem(list->topLevelItem(row));
            QCoreApplication::processEvents();
        }
        return qobject_cast<QPushButton*>(list->itemWidget(list->topLevelItem(row), 3));
    }

    // the row of a combination, nullptr when the list has none
    inline QTreeWidgetItem* extra_row(const QTreeWidget* list, const QString& skills) {
        for (int row = 0; row < list->topLevelItemCount(); row++) {
            if (list->topLevelItem(row)->text(0) == skills) {
                return list->topLevelItem(row);
            }
        }
        return nullptr;
    }

    // groups of three thresholds of different skills, one of each, 3^groups branches
    inline user_data::search_conditions one_of_three_groups(const data_structures::game_data& data, const std::size_t groups) {
        std::vector<std::string> names;
        std::set<int> skills;
        for (const data_structures::skill_threshold& threshold : data.thresholds_of_names(data.positive_thresholds_except({}))) {
            if (names.size() < 3 * groups && skills.insert(threshold.get_skill_id()).second) {
                names.push_back(threshold.get_name());
            }
        }
        std::vector<user_data::condition_group> subgroups;
        for (std::size_t group = 0; group < groups; group++) {
            subgroups.emplace_back("", 1, true, std::vector<user_data::condition_leaf>{{names.at(3 * group)}, {names.at(3 * group + 1)}, {names.at(3 * group + 2)}},
                                   std::vector<user_data::condition_group>());
        }
        return {user_data::condition_group("", std::nullopt, true, {}, std::move(subgroups)), true, true, 0, "", data_structures::exclusions(), 1000, 1};
    }

    // the game data of SETSMITH_DB copied into the directory, the user file is new
    inline app_files copied_game_data(const QTemporaryDir& directory) {
        const app_files files = app_files::in(directory.filePath("data"));
        if (!QFile::copy(qEnvironmentVariable("SETSMITH_DB"), to_qstring(files.get_game_data()))) {
            qFatal("cannot copy the game data");
        }
        return files;
    }

    // on Windows QFile::setPermissions does not reach the rights of a folder
    inline bool set_folder_writable(const QString& folder, const bool writable) {
#ifdef Q_OS_WIN
        const QString everyone = "*S-1-1-0";
        QStringList arguments = {QDir::toNativeSeparators(folder)};
        arguments += writable ? QStringList{"/remove:d", everyone} : QStringList{"/deny", everyone + ":(OI)(CI)(WD,AD)"};
        return QProcess::execute("icacls", arguments) == 0;
#else
        const QFileDevice::Permissions read = QFileDevice::ReadOwner | QFileDevice::ExeOwner;
        return QFile::setPermissions(folder, writable ? read | QFileDevice::WriteOwner : read);
#endif
    }

    // a light and a dark desktop for the pictures
    inline QPalette picture_palette(const bool dark) {
        const QColor window = dark ? QColor(43, 43, 47) : QColor(239, 239, 239);
        const QColor base = dark ? QColor(30, 30, 33) : QColor(255, 255, 255);
        const QColor text = dark ? QColor(232, 232, 232) : QColor(25, 25, 25);
        QPalette palette(text, window, window.lighter(130), window.darker(130), window.darker(115), text, text, base, window);
        palette.setColor(QPalette::Highlight, QColor(61, 174, 233));
        // the constructor gives the disabled group the same colors, a desktop palette greys it
        for (const QPalette::ColorRole role : {QPalette::WindowText, QPalette::Text, QPalette::ButtonText}) {
            palette.setColor(QPalette::Disabled, role, QColor(132, 132, 138));
        }
        return palette;
    }

    // a dark desktop theme whose window, base and button share one colour, as Fusion reads it
    inline QPalette low_contrast_dark_palette() {
        QPalette palette;
        const QColor window(0x17, 0x1a, 0x26);
        const QColor text(0xc3, 0xc7, 0xd1);
        for (const QPalette::ColorRole role : {QPalette::Window, QPalette::Base, QPalette::Button}) {
            palette.setColor(role, window);
        }
        for (const QPalette::ColorRole role : {QPalette::WindowText, QPalette::Text, QPalette::ButtonText}) {
            palette.setColor(role, text);
            palette.setColor(QPalette::Disabled, role, QColor(0x6d, 0x70, 0x7b));
        }
        palette.setColor(QPalette::AlternateBase, QColor(0x15, 0x18, 0x24));
        palette.setColor(QPalette::Highlight, QColor(0xc5, 0x0e, 0xd2));
        palette.setColor(QPalette::HighlightedText, QColor(0xfe, 0xfe, 0xfe));
        palette.setColor(QPalette::Link, QColor(0x30, 0x8c, 0xc6));
        palette.setColor(QPalette::Light, QColor(0x1d, 0x20, 0x2f));
        palette.setColor(QPalette::Midlight, QColor(0x1a, 0x1d, 0x2b));
        palette.setColor(QPalette::Mid, QColor(0x1a, 0x1d, 0x2b));
        palette.setColor(QPalette::Dark, QColor(0x14, 0x17, 0x21));
        palette.setColor(QPalette::Shadow, QColor(0x01, 0x01, 0x02));
        palette.setColor(QPalette::PlaceholderText, QColor(0x5f, 0x63, 0x6d));
        return palette;
    }

    // the light and dark picture palettes and a dark theme with little contrast
    inline std::vector<QPalette> contrast_palettes() {
        return {picture_palette(false), picture_palette(true), low_contrast_dark_palette()};
    }

    // the window of one tone with lists of the other, as some desktop themes have it
    inline QPalette mixed_palette(const bool dark_window) {
        QPalette palette = picture_palette(dark_window);
        const QPalette lists = picture_palette(!dark_window);
        for (const QPalette::ColorRole role : {QPalette::Base, QPalette::AlternateBase, QPalette::Text, QPalette::PlaceholderText}) {
            for (const QPalette::ColorGroup group : {QPalette::Active, QPalette::Inactive, QPalette::Disabled}) {
                palette.setColor(group, role, lists.color(group, role));
            }
        }
        return palette;
    }

    // the palette of a picture on the whole application, as a desktop has it, until the guard ends
    [[nodiscard]] inline auto picture_palette_scope(const bool dark) {
        const QPalette before = QApplication::palette();
        QApplication::setPalette(picture_palette(dark));
        return qScopeGuard([before] { QApplication::setPalette(before); });
    }

    // the picture of a widget built in one palette and switched to another, and of one built in the other
    template <typename Build>
    std::pair<QImage, QImage> switched_and_fresh(Build build, const QPalette& from, const QPalette& to, const QSize size = QSize(700, 900)) {
        const QPalette before = QApplication::palette();
        const auto restore = qScopeGuard([&before] { QApplication::setPalette(before); });
        QApplication::setPalette(to);
        auto fresh = build();
        fresh->resize(size);
        QCoreApplication::processEvents();
        const QImage fresh_picture = fresh->grab().toImage();
        QApplication::setPalette(from);
        auto switched = build();
        switched->resize(size);
        QCoreApplication::processEvents();
        QApplication::setPalette(to);
        // as in the window, Qt hands the new palette on before the own colours follow
        QCoreApplication::processEvents();
        recolour_tree(switched.get());
        QCoreApplication::processEvents();
        return {switched->grab().toImage(), fresh_picture};
    }

    // the WCAG 2 contrast ratio of two colours
    inline double contrast(const QColor& first, const QColor& second) {
        const auto luminance = [](const QColor& colour) {
            const auto channel = [](const double value) { return value <= 0.04045 ? value / 12.92 : std::pow((value + 0.055) / 1.055, 2.4); };
            return 0.2126 * channel(colour.redF()) + 0.7152 * channel(colour.greenF()) + 0.0722 * channel(colour.blueF());
        };
        const double one = luminance(first);
        const double other = luminance(second);
        return (std::max(one, other) + 0.05) / (std::min(one, other) + 0.05);
    }

    // the row of the list with this name
    inline QListWidgetItem* row_named(const QListWidget* list, const QString& name) {
        const QList<QListWidgetItem*> found = list->findItems(name, Qt::MatchExactly);
        return found.isEmpty() ? nullptr : found.front();
    }

    // where the style draws the check box or the text of a row
    inline QRect part_of_row(const QListWidget* list, const QListWidgetItem* item, const QStyle::SubElement part) {
        QStyleOptionViewItem option;
        option.initFrom(list->viewport());
        option.rect = list->visualItemRect(item);
        option.features = QStyleOptionViewItem::HasCheckIndicator | QStyleOptionViewItem::HasDisplay;
        option.text = item->text();
        option.font = list->font();
        option.fontMetrics = list->fontMetrics();
        return list->style()->subElementRect(part, &option, list);
    }

    // the list of one kind on the owned page: 0 materials, 1 decorations, 2 armor, 3 weapons
    // the rows of the reference list from the top, those of a group after its heading
    inline QModelIndexList reference_indexes(const reference_page& page) {
        const QAbstractItemModel* model = child<QTreeView>(page, "reference_list")->model();
        QModelIndexList out;
        for (int row = 0; row < model->rowCount(); row++) {
            const QModelIndex top = model->index(row, 0);
            out.append(top);
            for (int number = 0; number < model->rowCount(top); number++) {
                out.append(model->index(number, 0, top));
            }
        }
        return out;
    }

    // their texts
    inline QStringList reference_rows(const reference_page& page) {
        QStringList out;
        for (const QModelIndex& index : reference_indexes(page)) {
            out.append(index.data().toString());
        }
        return out;
    }

    // the chosen row, empty for none
    inline QString reference_choice(const reference_page& page) {
        const QTreeView* list = child<QTreeView>(page, "reference_list");
        const QModelIndexList chosen = list->selectionModel()->selectedIndexes();
        return chosen.isEmpty() ? QString() : chosen.first().data().toString();
    }

    inline void click_reference_row(const reference_page& page, const QString& name) {
        auto* list = child<QTreeView>(page, "reference_list");
        const auto row = static_cast<int>(reference_rows(page).indexOf(name));
        QVERIFY2(row >= 0, qPrintable(name));
        const QModelIndex index = reference_indexes(page).at(row);
        list->scrollTo(index);
        QTest::mouseClick(list->viewport(), Qt::LeftButton, {}, list->visualRect(index).center());
    }

    inline void click_reference_tab(const reference_page& page, const int tab) {
        auto* kinds = child<QTabBar>(page, "reference_kinds");
        QTest::mouseClick(kinds, Qt::LeftButton, {}, kinds->tabRect(tab).center());
    }

    // the first link to this name in the panel
    inline reference_link* reference_link_to(const reference_page& page, const QString& name) {
        for (reference_link* link : child<reference_panel>(page, "reference_panel")->findChildren<reference_link*>()) {
            if (link->get_name() == name) {
                return link;
            }
        }
        qFatal("no link to %s", qPrintable(name));
    }

    inline std::filesystem::path game_file() {
        return to_path(qEnvironmentVariable("SETSMITH_DB"));
    }

    // what reference_page reads on its own
    inline user_data::reference_book reference_book_of_game() {
        return user_data::reference_book::load(game_file());
    }

    inline int zone_called(const std::string& name) {
        const user_data::reference_book book = reference_book_of_game();
        const auto found = std::ranges::find_if(book.get_zones(), [&name](const auto& one) { return one.second.get_name() == name; });
        return found != book.get_zones().end() ? found->first : 0;
    }

    inline void open_reference_page(reference_page& page) {
        page.resize(1000, 700);
        page.set_game(reference()->game, reference()->icons, game_file());
        page.show();
        QVERIFY(QTest::qWaitForWindowExposed(&page));
    }

    inline QListView* owned_view(const owned_page& page, const int kind) {
        return child<QListView>(*child<QTabWidget>(page, "owned_kinds")->widget(kind), "owned_items");
    }

    inline QStringList owned_names(const owned_page& page, const int kind) {
        const QAbstractItemModel* model = owned_view(page, kind)->model();
        QStringList names;
        for (int row = 0; row < model->rowCount(); row++) {
            names.append(model->index(row, 0).data().toString());
        }
        return names;
    }

    inline QModelIndex owned_row(const owned_page& page, const int kind, const QString& name) {
        const QAbstractItemModel* model = owned_view(page, kind)->model();
        const QModelIndexList found = model->match(model->index(0, 0), Qt::DisplayRole, name, 1, Qt::MatchExactly);
        return found.isEmpty() ? QModelIndex() : found.front();
    }

    // the hunter gets one of each of these, as with Add…
    inline void own(const owned_page& page, const int kind, const QStringList& names) {
        std::vector<std::pair<std::string, int>> wanted;
        for (const QString& name : names) {
            wanted.emplace_back(name.toStdString(), 1);
        }
        qobject_cast<owned_model*>(owned_view(page, kind)->model())->add_owned(wanted);
    }

    // one of everything the list can hold
    inline void own_all(const owned_page& page, const int kind) {
        QStringList names;
        for (const auto& [name, icon] : qobject_cast<owned_model*>(owned_view(page, kind)->model())->missing()) {
            names.append(QString::fromStdString(name));
        }
        own(page, kind, names);
    }

    // clicks Add… of a list on the owned page and returns the dialog it opens
    inline QDialog* open_add_dialog(const owned_page& page, const int kind) {
        child<QPushButton>(*child<QTabWidget>(page, "owned_kinds")->widget(kind), "owned_add")->click();
        return child<QDialog>(page, "owned_add_dialog");
    }

    // ticks these rows of the dialog as a click would
    inline void tick_to_add(const QDialog& dialog, const QStringList& names) {
        const auto* list = child<QListWidget>(dialog, "names");
        for (const QString& name : names) {
            QListWidgetItem* row = row_named(list, name);
            if (row == nullptr) {
                qFatal("no row %s", qPrintable(name));
            }
            row->setCheckState(Qt::Checked);
        }
    }

    // false for a blank icon, whose pixels are all transparent
    inline bool has_drawn_pixels(const QImage& image) {
        const QImage pixels = image.convertToFormat(QImage::Format_ARGB32);
        for (int y = 0; y < pixels.height(); y++) {
            for (int x = 0; x < pixels.width(); x++) {
                if (qAlpha(pixels.pixel(x, y)) > 0) {
                    return true;
                }
            }
        }
        return false;
    }

    // the owned page on the reference game data with a new user file in the directory
    inline void open_owned_page(owned_page& page, const QTemporaryDir& directory) {
        page.set_store_file(to_path(directory.filePath("user-data.sqlite3")));
        page.set_game(reference()->game, reference()->icons);
    }

    // the set of the sketch, as set_cost_of_the_sketch of the app tests builds it
    inline std::optional<data_structures::armor_set> sketch_set(const std::string& head = "Fatalis Head Z", const std::string& jewel = "Fierce Jewel") {
        const user_data::loaded_game& game = *reference()->game;
        const user_data::search_conditions conditions(std::vector<std::string>{}, true, true, 0, "", data_structures::exclusions(), 1000, 100);
        const user_data::saved_set saved({head, "Fatalis Hide Z", "Fatalis Claw Z", "Fatalis Spine Z", "Fatalis Feet Z"}, 0, {{jewel, 5}}, {}, 0, 0, 0,
                                         0, {});
        const user_data::resolved_search resolved =
            user_data::resolve(user_data::saved_search(1, "2026-11-19T12:00:00Z", "Sketch", conditions, {saved}), game.get_data(), game.get_recipes(), game.get_weapons());
        return resolved.get_sets().size() == 1 ? resolved.get_sets().front() : std::nullopt;
    }

    // a user file where the hunter has Fatalis Head Z and two Fierce Jewels
    inline void own_the_sketch_start(const QTemporaryDir& directory) {
        const std::filesystem::path store_file = to_path(directory.filePath("user-data.sqlite3"));
        user_data::owned_records owned_rows = user_data::owned_records::open(store_file);
        owned_rows.set_armor(1, "Fatalis Head Z", 0);
        owned_rows.set_decoration("Fierce Jewel", 2, 0);
    }

    // the sketch set by name
    inline user_data::saved_set sketch_saved() {
        return {{"Fatalis Head Z", "Fatalis Hide Z", "Fatalis Claw Z", "Fatalis Spine Z", "Fatalis Feet Z"}, 0, {{"Fierce Jewel", 5}}, {}, 0, 0, 0, 0, {}};
    }

    // the sketch set as a goal in the user file of the directory, read back through goals
    inline user_data::resolved_goal sketch_goal(const QTemporaryDir& directory, goal_state& goals, const bool blademaster = true,
                                         const std::string& weapon = "Knockout Dragonsword", const user_data::named_choices& choices = {}) {
        const user_data::loaded_game& game = *reference()->game;
        const std::filesystem::path file = to_path(directory.filePath("user-data.sqlite3"));
        (void) user_data::goal_records::open(file).add_goal("2026-11-21T12:00:00Z", "Sketch goal", user_data::goal_content(blademaster, true, sketch_saved(), weapon, {}, choices));
        goals.set_file(file);
        return user_data::resolve_goal(goals.get().front(), game.get_data(), game.get_weapons(), game.get_decoration_costs());
    }

    inline int labels_named(const QWidget& parent, const char* name) {
        return static_cast<int>(parent.findChildren<QLabel*>(name).size());
    }

    inline std::unique_ptr<found_card> sketch_card(const data_structures::armor_set& set, exclusion_list* exclusions, owned_state* owned) {
        return std::make_unique<found_card>(set, reference()->game, reference()->icons, std::vector<std::string>{}, "Knockout Dragonsword", true, true, exclusions, owned);
    }

    inline QString money(const qulonglong value) {
        return QLocale().toString(value) + "z";
    }

    // the old parts of a redrawn cost section are gone
    inline void settle() {
        QApplication::processEvents();
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    }

    inline QCheckBox* have_box(const set_card& card, const QString& name) {
        for (QCheckBox* box : card.findChildren<QCheckBox*>()) {
            if (box->accessibleName() == "Have " + name) {
                return box;
            }
        }
        return nullptr;
    }

    // the count of a material by its text, of a decoration in the table by its accessible name
    inline have_label* count_label(const QWidget& parent, const QString& name) {
        for (have_label* label : parent.findChildren<have_label*>()) {
            if (label->text().startsWith(name + " ") || label->accessibleName().startsWith("Have " + name + " ")) {
                return label;
            }
        }
        return nullptr;
    }

    // the box a click on the count opens
    inline QSpinBox* open_count_box(have_label& label) {
        QTest::mouseClick(&label, Qt::LeftButton);
        return label.window()->findChild<QSpinBox*>("have_box");
    }

    // the open card with its By piece table open
    inline void open_cost_table(set_card& card) {
        card.toggle();
        auto* by_piece = card.findChild<QToolButton*>("by_piece");
        QVERIFY(by_piece != nullptr);
        by_piece->click();
    }

    // what a save holds for the hunter in this slot
    inline user_data::owned_list owned_in_save(const QString& save, const std::size_t slot) {
        const user_data::loaded_game& game = *reference()->game;
        return save_game::owned_from(save_game::hunters_of(save_game::unlock(save_game::read_file(to_path(save)), game.get_save_cipher())).at(slot), game);
    }

    inline std::vector<tip_window*> tips_on_screen(const bool pinned) {
        std::vector<tip_window*> out;
        for (QWidget* window : QApplication::topLevelWidgets()) {
            if (auto* tip = dynamic_cast<tip_window*>(window); tip != nullptr && tip->isVisible() && tip->is_pinned() == pinned) {
                out.push_back(tip);
            }
        }
        return out;
    }

    // the tip on the screen that is not pinned, nothing when none shows
    inline tip_window* shown_tip() {
        const std::vector<tip_window*> tips = tips_on_screen(false);
        return tips.empty() ? nullptr : tips.front();
    }

    // rests the mouse on this place of the widget, returns what the tip says, empty without one
    inline QStringList tip_at(QWidget& widget, const QPoint& at) {
        QHelpEvent event(QEvent::ToolTip, at, widget.mapToGlobal(at));
        QApplication::sendEvent(&widget, &event);
        const tip_window* tip = shown_tip();
        return tip != nullptr ? tip->text_lines() : QStringList();
    }

    inline QStringList tip_over(QWidget& widget) {
        return tip_at(widget, widget.rect().center());
    }

    // over a row of a view, which has to be shown
    inline QStringList tip_over(QAbstractItemView& view, const QModelIndex& index) {
        view.scrollTo(index);
        return tip_at(*view.viewport(), view.visualRect(index).center());
    }

    inline int item_id_of(const std::string& name) {
        const std::vector<user_data::material_entry>& materials = reference()->game->get_materials();
        return std::ranges::find(materials, name, &user_data::material_entry::get_name)->get_item_id();
    }

    inline user_data::gear_ref piece_ref(const std::string& name) {
        for (const data_structures::armor_piece_record& record : reference()->game->get_data().get_armor_pieces()) {
            if (record.get_piece()->get_name() == name) {
                return {user_data::gear_kind::piece, record.get_piece()->get_id()};
            }
        }
        qFatal("no piece %s", name.c_str());
    }

    // a male hunter after the first village quests: two materials, nothing worn
    inline void write_new_hunter(const app_files& files) {
        user_data::owned_records::open(files.get_user_data())
            .replace_owned(user_data::save_source("/saves/MHP2NDG.BIN", 0, "New", "2026-12-25T10:00:00Z"),
                           user_data::owned_list({{"Iron Ore", 5}, {"Sm Monster Bone", 9}}, {}, {}, {}, 1000, search_logic::hunter_sex::male,
                                                 user_data::hunter_progress({"Iron Ore", "Sm Monster Bone"}, 4)));
    }

    // the made up save of the app tests in the directory, with the keys of the reference game data
    inline QString made_up_save_file(const QTemporaryDir& directory) {
        const user_data::loaded_game& game = *reference()->game;
        const QString file = directory.filePath("MHP2NDG.BIN");
        QFile writing(file);
        if (!writing.open(QIODevice::WriteOnly)) {
            qFatal("cannot write the made up save");
        }
        const std::string bytes = save_game_test::made_up_save(save_game_test::sample_hunters(game), game.get_save_cipher());
        writing.write(bytes.data(), static_cast<qint64>(bytes.size()));
        return file;
    }

    // what the hunter in this slot of the made up save holds
    inline user_data::owned_list sample_owned(const std::size_t slot) {
        const user_data::loaded_game& game = *reference()->game;
        return save_game::owned_from(save_game_test::sample_hunters(game).at(slot), game);
    }

    // the rows of a list as sorted lines, to compare lists read in another order
    inline std::vector<std::string> owned_lines(const user_data::owned_list& owned) {
        std::vector<std::string> out;
        for (const user_data::owned_material& material : owned.get_materials()) {
            out.push_back("material " + material.get_name() + " " + std::to_string(material.get_count()));
        }
        for (const user_data::owned_decoration& decoration : owned.get_decorations()) {
            out.push_back("decoration " + decoration.get_name() + " " + std::to_string(decoration.get_in_box()) + " " + std::to_string(decoration.get_attached()));
        }
        for (const user_data::owned_armor& piece : owned.get_armor()) {
            out.push_back("armor " + std::to_string(piece.get_type()) + " " + piece.get_name() + " " + std::to_string(piece.get_level()));
        }
        for (const user_data::owned_weapon& weapon : owned.get_weapons()) {
            std::string line = "weapon " + std::to_string(weapon.is_ranged()) + " " + weapon.get_name();
            if (weapon.get_bowgun()) {
                line += " stage " + std::to_string(weapon.get_bowgun()->get_stage());
                for (const data_structures::bowgun_attachment attachment : weapon.get_bowgun()->get_attachments()) {
                    line += " " + std::to_string(std::to_underlying(attachment));
                }
            }
            out.push_back(line);
        }
        if (owned.get_money()) {
            out.push_back("money " + std::to_string(*owned.get_money()));
        }
        std::ranges::sort(out);
        return out;
    }

    inline void write_text(const QString& file, const QByteArray& text) {
        QFile writing(file);
        QVERIFY(writing.open(QIODevice::WriteOnly));
        writing.write(text);
    }


    // the open card with its weapon section open
    inline void open_weapon_section(set_card& card) {
        if (!card.is_open()) {
            card.toggle();
        }
        auto* toggle = card.findChild<QToolButton*>("weapon_toggle");
        QVERIFY(toggle != nullptr);
        toggle->click();
        settle();
    }


    // Choose Weapon of the open weapon section
    inline weapon_dialog* open_weapon_dialog(set_card& card) {
        auto* change = card.findChild<QPushButton*>("change_weapon");
        if (change == nullptr) {
            return nullptr;
        }
        change->click();
        return card.findChild<weapon_dialog*>();
    }

    // the row of the shown class with this value, nothing without one
    inline QModelIndex weapon_row(const weapon_dialog& dialog, const QVariant& value, const int role) {
        const QAbstractItemModel* model = dialog.findChild<QTreeView*>("weapon_list")->model();
        for (int row = 0; row < model->rowCount(); row++) {
            if (model->index(row, 0).data(role) == value) {
                return model->index(row, 0);
            }
        }
        return {};
    }

    inline void choose_weapon_row(set_card& card, const QVariant& value, const int role) {
        weapon_dialog* dialog = open_weapon_dialog(card);
        QVERIFY(dialog != nullptr);
        auto* classes = dialog->findChild<QComboBox*>("weapon_class");
        for (int index = 0; index < classes->count(); index++) {
            classes->setCurrentIndex(index);
            if (const QModelIndex row = weapon_row(*dialog, value, role); row.isValid()) {
                dialog->findChild<QTreeView*>("weapon_list")->setCurrentIndex(row);
                dialog->findChild<QPushButton*>("choose_weapon")->click();
                settle();
                return;
            }
        }
        dialog->reject();
        QVERIFY2(false, qPrintable(value.toString()));
    }

    inline void choose_no_weapon(set_card& card) {
        weapon_dialog* dialog = open_weapon_dialog(card);
        QVERIFY(dialog != nullptr);
        child<QPushButton>(*dialog, "no_weapon")->click();
        settle();
    }

    inline void choose_weapon(set_card& card, const QString& name) {
        choose_weapon_row(card, name, Qt::DisplayRole);
    }

    // names are not unique
    inline void choose_weapon_id(set_card& card, const int id) {
        choose_weapon_row(card, id, weapon_table_model::ID_ROLE);
    }

    // the free slots of the card, each counted by its size
    inline int free_slot_total(const set_card& card) {
        auto* free = card.findChild<QLabel*>("free_slots");
        int total = 0;
        if (free == nullptr) {
            return -1;
        }
        for (const QRegularExpressionMatch& match : QRegularExpression("(\\d)-slot ×(\\d+)").globalMatch(free->text())) {
            total += match.captured(1).toInt() * match.captured(2).toInt();
        }
        return total;
    }


    // the node of the weapon tree for this weapon name
    inline QFrame* tree_node(const set_card& card, const std::string& name) {
        const std::optional<data_structures::weapon> weapon = reference()->game->get_weapons().find(name);
        return weapon ? card.findChild<QFrame*>(QString("weapon_node_%1").arg(weapon->get_id())) : nullptr;
    }


    inline void click_node(set_card& card, const std::string& name) {
        QFrame* node = tree_node(card, name);
        QVERIFY2(node != nullptr, name.c_str());
        QTest::mouseClick(node, Qt::LeftButton);
        settle();
    }


    // opens or closes the table of the ways to the weapon
    inline void click_change_start(set_card& card) {
        auto* button = card.findChild<QPushButton*>("change_start");
        QVERIFY2(button != nullptr, qPrintable(card.weapon_text()));
        button->click();
        settle();
    }

    inline QTreeWidget* ways_of(const set_card& card) {
        return card.findChild<QTreeWidget*>("weapon_ways");
    }

    // nothing when the table has no such way
    inline QTreeWidgetItem* way_row(const set_card& card, const QString& start, const QString& how, const QString& through = {}) {
        const QTreeWidget* ways = ways_of(card);
        for (int row = 0; ways != nullptr && row < ways->topLevelItemCount(); row++) {
            QTreeWidgetItem* item = ways->topLevelItem(row);
            if (item->text(0) == start && item->text(1) == through && item->text(2) == how) {
                return item;
            }
        }
        return nullptr;
    }

    inline void click_way(set_card& card, QTreeWidgetItem* row) {
        QVERIFY2(row != nullptr, qPrintable(card.weapon_text()));
        QTreeWidget* ways = ways_of(card);
        // the rows get their places when the card is shown
        if (!card.isVisible()) {
            card.resize(980, 1000);
            card.show();
            QCoreApplication::processEvents();
        }
        ways->scrollToItem(row);
        QTest::mouseClick(ways->viewport(), Qt::LeftButton, {}, ways->visualItemRect(row).center());
        settle();
    }

    // opens the table and clicks the row
    inline void pick_way(set_card& card, const QString& start, const QString& how, const QString& through = {}) {
        click_change_start(card);
        click_way(card, way_row(card, start, how, through));
    }

    inline void click_owned(set_card& card) {
        auto* box = card.findChild<QCheckBox*>("weapon_owned");
        QVERIFY(box != nullptr);
        box->click();
        settle();
    }

    inline QCheckBox* mod_box(const set_card& card, const data_structures::bowgun_attachment attachment) {
        return card.findChild<QCheckBox*>(QString("mod_attachment_%1").arg(std::to_underlying(attachment)));
    }


    // the Upgrade sum of the cost text in zenny
    inline qulonglong upgrade_of(const set_card& card) {
        const QString text = QRegularExpression("Upgrade ([^ ]+)  defence").match(card.cost_text()).captured(1);
        return QLocale().toULongLong(text.chopped(1));
    }


    // Guts on the top, one of Focus and Attack Up (Small) below, in a shown form
    inline void show_form_with_a_group(search_form& form) {
        form.set_choices(made_up_choices());
        const user_data::condition_group tree("", std::nullopt, true, {{"Guts"}}, {{"", 1, true, {{"Focus"}, {"Attack Up (Small)"}}, {}}});
        QVERIFY(form.set_conditions(user_data::search_conditions(tree, true, true, 0, "", data_structures::exclusions(), 1000, 100)).empty());
        form.resize(420, 800);
        form.show();
        form.activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(&form));
    }


    // a click through the window, so that it reaches the child under the pointer
    inline void click_in_window(search_form& form, const QWidget* target) {
        QTest::mouseClick(form.windowHandle(), Qt::LeftButton, {}, target->mapTo(&form, target->rect().center()));
    }


    // the screen around the window and an open menu, as a person sees it
    inline bool save_screen(const QWidget& window, const QWidget* menu, const QString& path) {
        QRect area = window.frameGeometry();
        if (menu != nullptr) {
            area = area.united(menu->geometry());
        }
        // a popup is painted a moment after it shows
        QTest::qWait(300);
        QScreen* screen = window.screen();
        return screen->grabWindow(0, area.x(), area.y(), area.width(), area.height()).save(path);
    }


    // the editor of a row, opened as by a double click; what the hunter lacks gets a row with nothing in it first
    inline QWidget* open_owned_editor(owned_page& page, const int kind, const QString& name) {
        auto* kinds = child<QTabWidget>(page, "owned_kinds");
        kinds->setCurrentIndex(kind);
        QListView* view = owned_view(page, kind);
        if (!owned_row(page, kind, name).isValid()) {
            own(page, kind, {name});
            const QModelIndex added = owned_row(page, kind, name);
            kind < 2 ? view->model()->setData(added, 0, owned_model::count_role) : view->model()->setData(added, Qt::Unchecked, Qt::CheckStateRole);
        }
        const QModelIndex row = owned_row(page, kind, name);
        view->setCurrentIndex(row);
        view->edit(row);
        return child<QWidget>(*kinds->widget(kind), "owned_editor");
    }


    // the money still needed for the goal with what the hunter has now
    inline qulonglong goal_price(const user_data::resolved_goal& goal, const owned_state& owned) {
        const user_data::loaded_game& game = *reference()->game;
        return user_data::progress_of(user_data::cost_of_set(*goal.get_set(), goal.get_weapon_id(), owned.get(), goal.get_choices(), game.get_armor_costs(false),
                                                             game.get_weapons(), game.get_decoration_costs()).value())
            .get_price();
    }


    inline QPushButton* save_set(const set_card& card) {
        return card.findChild<QPushButton*>("save_set");
    }

    inline QLineEdit* save_name(const set_card& card) {
        return card.findChild<QLineEdit*>("save_name");
    }


    // the ids of the shown goal cards
    inline std::vector<int> goal_ids(const saved_sets_page& page) {
        std::vector<int> ids;
        for (const goal_card* card : page.cards()) {
            ids.push_back(card->goal_id());
        }
        return ids;
    }


    // the saved sets page of the window and its tab text
    // the tab widget that has the page as one of its tabs
    inline QTabWidget* tabs_of(const QWidget& window, const QWidget* page) {
        for (QTabWidget* tabs : window.findChildren<QTabWidget*>()) {
            if (tabs->indexOf(page) >= 0) {
                return tabs;
            }
        }
        return nullptr;
    }

    inline std::pair<saved_sets_page*, QString> saved_tab(const main_window& window) {
        auto* page = window.findChild<saved_sets_page*>("saved_sets_page");
        QTabWidget* tabs = page != nullptr ? tabs_of(window, page) : nullptr;
        return {page, tabs != nullptr ? tabs->tabText(tabs->indexOf(page)) : QString()};
    }

    // brings the page of the Saved tab to the front
    inline void show_saved(const QWidget& window, const char* page) {
        auto* saved = child<QTabWidget>(window, "saved_tabs");
        auto* tabs = child<QTabWidget>(window, "right_tabs");
        tabs->setCurrentWidget(child<QWidget>(window, "saved_page"));
        saved->setCurrentWidget(child<QWidget>(window, page));
    }

    // a tree of the made-up choices: Guts on the top, Sharp with Focus and a switched off Attack Up (Small), an unnamed switched off group
    inline user_data::condition_group history_tree() {
        return {"", std::nullopt, true, {{"Guts"}},
                {{"Sharp", 1, true, {{"Focus"}, {"Attack Up (Small)", false}}, {}}, {"", std::nullopt, false, {{"Abnormal Sts Atk Up"}}, {}}}};
    }

    // a form of the made-up choices holding history_tree, without history
    inline void fill_history_form(search_form& form) {
        form.set_choices(made_up_choices());
        (void) form.set_conditions(user_data::search_conditions(history_tree(), true, true, 0, "", data_structures::exclusions(), 1000, 100));
        form.clear_history();
    }

    inline user_data::condition_group form_tree(const search_form& form) {
        return form.conditions().get_condition();
    }

    struct listed_search {
        std::string saved_at;
        std::string name;
        std::size_t sets;
    };

    // a user file with searches for Guts and Focus with Iron Sword and two left out pieces, each with its count of sets
    inline std::filesystem::path searches_file(const QTemporaryDir& directory, const std::vector<listed_search>& listed) {
        const std::filesystem::path file = to_path(directory.filePath("user-data.sqlite3"));
        user_data::saved_searches store = user_data::saved_searches::open(file);
        const user_data::search_conditions conditions({"Guts", "Focus"}, true, true, 0, "Iron Sword", data_structures::exclusions({"Helm A", "Mail A"}, {}, {}, 1, 10), 1000, 100);
        for (const listed_search& one : listed) {
            (void) store.save(one.saved_at, one.name, conditions, std::vector<user_data::saved_set>(one.sets, sketch_saved()));
        }
        return file;
    }

    // Attack Up (Medium) and (Large), the form keeps only Large
    inline user_data::search_conditions attack_search() {
        return {{"Attack Up (Medium)", "Attack Up (Large)"}, true, true, 0, "", data_structures::exclusions(), 1000, 100};
    }

    // Guts and a skill, a piece and a weapon no game data has, as of a search saved with other game data
    inline user_data::search_conditions search_with_missing_names() {
        return {{"Guts", "Nope"}, true, true, 0, "No Such Sword", data_structures::exclusions({"Leather Helm", "No Such Helm"}, {}, {}, 1, 10), 1000, 100};
    }

    // the text of the tab that shows the named page
    inline QString tab_text(const QWidget& window, const char* page) {
        const QWidget* shown = child<QWidget>(window, page);
        const QTabWidget* tabs = tabs_of(window, shown);
        return tabs != nullptr ? tabs->tabText(tabs->indexOf(shown)) : QString();
    }

    // presses Open on the card at index of the saved searches
    inline void click_open(const QWidget& window, const std::size_t index) {
        child<QPushButton>(*child<saved_searches_page>(window, "saved_searches_page")->cards().at(index), "search_open")->click();
    }

    inline QAbstractButton* open_button_of(const QMessageBox& question) {
        for (QAbstractButton* button : question.buttons()) {
            if (button->text() == "Open") {
                return button;
            }
        }
        return nullptr;
    }

    // opens the search card at index and presses its Delete
    inline void delete_search_card(const saved_searches_page& page, const std::size_t index) {
        search_card* card = page.cards().at(index);
        card->toggle();
        child<QPushButton>(*card, "search_delete")->click();
        settle();
    }

    // opens the card at index and presses its Delete
    inline void delete_goal_card(const saved_sets_page& page, const std::size_t index) {
        set_card* card = page.cards().at(index);
        card->toggle();
        child<QPushButton>(*card, "goal_delete")->click();
        settle();
    }

    // steps a to e, each the next state of an int from 0 to 5
    inline void push_five(QUndoStack& stack, int& state) {
        for (int step = 1; step <= 5; step++) {
            state = step;
            stack.push(new snapshot_command<int>(QString(QChar('a' + step - 1)), step - 1, step, [&state](const int value) { state = value; }));
        }
    }

    // the list in the menu of a history button, filled as when the menu opens
    inline QListWidget* history_list(const history_button& button) {
        Q_EMIT button.menu()->aboutToShow();
        auto* action = qobject_cast<QWidgetAction*>(button.menu()->actions().value(0));
        return action == nullptr ? nullptr : qobject_cast<QListWidget*>(action->defaultWidget());
    }

    inline QStringList history_texts(const history_button& button) {
        QStringList texts;
        QListWidget* list = history_list(button);
        for (int row = 0; list != nullptr && row < list->count(); row++) {
            texts.append(list->item(row)->text());
        }
        return texts;
    }

    inline std::vector<int> selected_rows(const QListWidget& list) {
        std::vector<int> rows;
        for (int row = 0; row < list.count(); row++) {
            if (list.item(row)->isSelected()) {
                rows.push_back(row);
            }
        }
        return rows;
    }
}

#endif //SETSMITH_GUI_TEST_SUPPORT_H
