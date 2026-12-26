#ifndef SETSMITH_SEARCH_FORM_H
#define SETSMITH_SEARCH_FORM_H

#include <array>
#include <memory>
#include <optional>
#include <vector>

#include <QWidget>

#include "exclusion_kind.h"
#include "hunter_kind.h"
#include "data_structures/skill_threshold.h"
#include "data_structures/weapon.h"
#include "search_logic/hunter_sex.h"
#include "search_session/form_choices.h"
#include "search_session/loaded_game.h"
#include "user_data/condition_group.h"
#include "user_data/condition_tree.h"
#include "user_data/missing_name.h"
#include "user_data/search_conditions.h"

class reason_line;
class QCheckBox;
class QComboBox;
class QLabel;
class condition_diagram;
class QPushButton;
class QRadioButton;
class QSpinBox;
class skill_icons;
class QSplitter;
class exclusion_list;
class name_picker;
class game_icons;
class owned_state;
class QUndoStack;
struct skills_state;

// the conditions of a search, every name picked from the game data
class search_form : public QWidget {
    Q_OBJECT

private:
    // "any" penalties, the command line's default, which no set reaches
    static constexpr int ANY_PENALTIES = user_data::ANY_PENALTIES;

    std::vector<data_structures::weapon> weapons;
    // the thresholds of the skill list with their skills and values
    std::vector<data_structures::skill_threshold> threshold_levels;
    user_data::condition_group tree = user_data::condition_group::all_of({});
    // the group the skill list adds to
    user_data::group_path selected;
    condition_diagram* diagram = nullptr;
    name_picker* skills = nullptr;
    QRadioButton* male = nullptr;
    QRadioButton* female = nullptr;
    // shown while a save sets the sex
    QLabel* sex_source = nullptr;
    std::optional<search_logic::hunter_sex> locked_sex;
    // opens Choose Weapon, works once there is a game
    QPushButton* weapon_button = nullptr;
    weapon_pick weapon = hunter_kind::blademaster;
    std::shared_ptr<const user_data::loaded_game> game;
    std::shared_ptr<const game_icons> icons;
    const owned_state* owned = nullptr;
    QSpinBox* weapon_slots = nullptr;
    QComboBox* max_penalties = nullptr;
    QSpinBox* min_rarity = nullptr;
    QSpinBox* max_rarity = nullptr;
    QCheckBox* only_reachable = nullptr;
    // it was ticked when the progress was forgotten, Undo of Reset ticks it again
    bool reach_wanted = false;
    QSpinBox* max_solutions = nullptr;
    exclusion_list* exclusions = nullptr;
    // the names of the game data, a name outside them is missing
    std::array<std::vector<std::string>, EXCLUSION_KINDS> known;
    // the history of the tree, every change of the player one step
    QUndoStack* skills_steps = nullptr;
    QSplitter* skills_splitter = nullptr;
    QWidget* diagram_part = nullptr;
    QLabel* add_target = nullptr;
    // the player moved the splitter or it was restored, the diagram no longer sizes itself
    bool sized_by_player = false;

    // the diagram area as high as the tree, up to DIAGRAM_HEIGHT
    void fit_diagram();
    QPushButton* leave_out_summary = nullptr;
    QPushButton* search_button = nullptr;
    QPushButton* extra_button = nullptr;
    // why Search and Extra skills do not work
    reason_line* search_reason = nullptr;

    // nothing for a kind of hunter
    [[nodiscard]] const data_structures::weapon* chosen_weapon() const;
    // the name, icon and slots; tells changed once when it is another one
    void choose_weapon(const weapon_pick& pick);
    void show_weapon();
    void open_weapons();
    void select_penalties(int value);
    [[nodiscard]] std::vector<std::string> unknown_thresholds(std::vector<std::string> names) const;
    // the names of the game data go into the list of their kind, returns the others
    [[nodiscard]] std::vector<std::string> keep_known(exclusion_kind kind, const std::vector<std::string>& wanted, exclusion_lists& lists) const;
    void show_leave_out_count();
    // keeps the highest threshold of each skill in every group, tells changed when the tree is new
    // a new tree is a step of the history with the text step
    void change_tree(const user_data::condition_group& new_tree, const user_data::group_path& new_selected, const QString& step);
    // a state of the history, without a step
    void apply_skills(const skills_state& state);
    // the diagram, the checks of the selected group with the lower thresholds blocked and the buttons
    void show_condition();

public:
    // the splitter between the diagram and the skill list, for the settings; empty while the player never moved it
    [[nodiscard]] QByteArray skills_layout() const;
    void restore_skills_layout(const QByteArray& state);
    // how much wider the diagram area must be for a tree of one group of up to nine skills with the widest skill name, below zero when it is wider
    [[nodiscard]] int width_short_of_one_group() const;

    // the highest the diagram area grows above the skill list by itself
    static constexpr int DIAGRAM_HEIGHT = 180;

    explicit search_form(exclusion_list* exclusions, QWidget* parent = nullptr);

    void set_choices(const user_data::form_choices& choices);

    // for Choose Weapon, nothing without game data
    void set_game(std::shared_ptr<const user_data::loaded_game> game, std::shared_ptr<const game_icons> icons, const owned_state* owned);

    // the icons of the skills to pick, kept for later choices
    void set_skill_icons(std::shared_ptr<const skill_icons> icons);

    [[nodiscard]] user_data::search_conditions conditions() const;

    // what conditions() gives after set_conditions(wanted), the form stays as it is
    [[nodiscard]] user_data::search_conditions as_filled(const user_data::search_conditions& wanted) const;

    // names the choices do not have are left out and returned with their kind, the top is selected; a locked sex stays
    std::vector<user_data::missing_name> set_conditions(const user_data::search_conditions& wanted);

    // the sex of a read save, chosen and locked; nothing unlocks it and keeps the choice
    void set_hunter_sex(std::optional<search_logic::hunter_sex> sex);

    [[nodiscard]] search_logic::hunter_sex sex() const;

    // whether a read save tells what the hunter can get, without it the search cannot ask for that
    void set_reach_known(bool is_known);

    // thresholds of the Extra skills tab at the end of the top, a higher threshold replaces the lower one of its skill
    void add_skills(const std::vector<std::string>& thresholds);

    [[nodiscard]] QUndoStack* skills_history() const {
        return skills_steps;
    }

    // forgets the steps of the Skills box; the state now is where the history starts
    void clear_history();

    // a search from elsewhere in the window, only when Search would start one
    void request_search();

Q_SIGNALS:
    void search_requested();
    void extra_requested();
    void leave_out_requested();
    // any condition or exclusion
    void changed();
};

#endif //SETSMITH_SEARCH_FORM_H
