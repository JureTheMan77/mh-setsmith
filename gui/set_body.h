//
// The open part of a set the game data builds: pieces, jewels, weapon, skills and the cost
//

#ifndef SETSMITH_SET_BODY_H
#define SETSMITH_SET_BODY_H

#include <array>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <tuple>
#include <vector>

#include <QWidget>

#include "card_set.h"
#include "damage/target.h"
#include "exclusion_kind.h"
#include "game_icons.h"
#include "search_session/loaded_game.h"
#include "search_session/weapon_damage.h"
#include "weapon_facts.h"

class QGridLayout;
class QLabel;
class QToolButton;
class cost_section;
class damage_worker;
class exclusion_list;
class owned_state;
class weapon_section;

class set_body : public QWidget {
    Q_OBJECT

private:
    card_set content;
    std::shared_ptr<const user_data::loaded_game> game;
    std::shared_ptr<const game_icons> icons;
    // nothing: no leave out buttons
    exclusion_list* exclusions = nullptr;
    cost_section* cost = nullptr;
    // nothing: the hunter has nothing
    owned_state* owned = nullptr;
    std::optional<weapon_facts> weapon_values;
    damage_worker* worker = nullptr;
    QLabel* defence = nullptr;
    // the Owned list or the monster changed while the body was hidden
    bool stale = false;
    // the weapon row, drawn again when the weapon changes
    QGridLayout* pieces_grid = nullptr;
    int weapon_grid_row = 0;
    std::vector<int> weapon_jewels;
    std::array<int, 6> free_room{};
    QLabel* free_label = nullptr;
    QToolButton* weapon_toggle = nullptr;
    weapon_section* weapon_part = nullptr;
    std::vector<QWidget*> weapon_cells;
    QWidget* weapon_jewels_row = nullptr;
    // the name and the button behind it
    QWidget* weapon_name_row = nullptr;
    // every name with the lock on its icon, the widget with its tooltip and the tooltip without the lock
    std::vector<std::tuple<exclusion_kind, std::string, QLabel*, QWidget*, QString>> locks;
    // every name with its label and its button
    std::vector<std::tuple<exclusion_kind, std::string, QLabel*, QToolButton*>> marks;

    // without the leave out buttons the icon takes their column too, or its gap would stay
    [[nodiscard]] int icon_span() const;
    [[nodiscard]] QToolButton* leave_out_button(exclusion_kind kind, const std::string& name, QLabel* label, QWidget* parent);
    [[nodiscard]] QWidget* jewels_row(const std::vector<int>& jewels, QWidget* parent);
    void show_exclusions();
    void show_locks();
    // icon, name, slots and values of the weapon, the free slots it leaves and the defence with it
    void show_weapon();
    // what the weapon does with the set, the damage is nothing while it is counted
    void show_weapon_values(const data_structures::weapon& chosen, const user_data::weapon_damage* damage);
    [[nodiscard]] std::optional<data_structures::weapon> chosen_weapon() const;
    [[nodiscard]] data_structures::bowgun_state state_of(const data_structures::weapon& chosen) const;
    [[nodiscard]] user_data::target target() const;
    [[nodiscard]] std::set<int> reached() const;
    // the name of the row without a weapon: the kind, or the name the data no longer has
    [[nodiscard]] QString no_weapon_name() const;

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

public:
    // exclusions is nothing without leave out buttons, top_row stands under the first line
    set_body(const card_set& content, std::shared_ptr<const user_data::loaded_game> game, std::shared_ptr<const game_icons> icons, exclusion_list* exclusions,
             owned_state* owned, QWidget* top_row, QWidget* parent);
    [[nodiscard]] cost_section* get_cost() const {
        return cost;
    }
    // turns Change of the weapon off
    void keep_weapon();
    // of the pieces, the skills and the weapon chosen now, as the game adds them
    [[nodiscard]] int get_defence() const;
    [[nodiscard]] QString cost_text() const;
    // empty while the weapon section is closed
    [[nodiscard]] QString weapon_text() const;
    // draws the cost and the weapon again when the Owned list or the monster changed while the body was hidden
    void catch_up();
};

#endif //SETSMITH_SET_BODY_H
