//
// Choose Weapon of a card: the weapons that fit the set with their values in it, to sort and filter
//

#ifndef SETSMITH_WEAPON_DIALOG_H
#define SETSMITH_WEAPON_DIALOG_H

#include <functional>
#include <memory>
#include <optional>
#include <vector>

#include <QDialog>

#include "data_structures/skill_threshold.h"
#include "data_structures/weapon.h"
#include "game_icons.h"
#include "hunter_kind.h"
#include "search_session/loaded_game.h"
#include "search_session/weapon_damage.h"
#include "user_data/cost_choices.h"
#include "user_data/owned_list.h"

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QTreeView;
class monster_state;
class weapon_filter;
class weapon_table_model;

class weapon_dialog : public QDialog {
    Q_OBJECT

private:
    weapon_table_model* table = nullptr;
    weapon_filter* filter = nullptr;
    QTreeView* list = nullptr;
    QComboBox* classes = nullptr;
    QComboBox* attributes = nullptr;
    QComboBox* monsters = nullptr;
    QComboBox* monster_ranks = nullptr;
    QCheckBox* monster_attacks = nullptr;
    QCheckBox* close_coating = nullptr; // of a bow
    QPushButton* choose = nullptr;
    QLineEdit* name = nullptr;
    QLabel* skills = nullptr;
    std::shared_ptr<const game_icons> icons;
    std::vector<data_structures::skill_threshold> thresholds;
    // the last choice of the player, at first the weapon of the card, chosen again whenever it is shown
    std::optional<weapon_pick> picked;
    const bool searching;
    // the rows change, what gets selected meanwhile is no choice of the player
    bool rows_change = false;

    void show_class();
    // the elements and statuses the weapons of the class have
    void fill_attributes(data_structures::weapon_class kind);
    void show_attribute();
    // No monster and every monster of the game with its ranks and the coating, the choice is shared with the cards
    void fill_monsters(const std::shared_ptr<const user_data::loaded_game>& game, monster_state* chosen);
    // the ones it is hunted in, the closest to the wanted one is shown
    void show_ranks_of(const user_data::target& monster, user_data::hunt_rank wanted);
    // as wide as its numbers, which come after the rest
    void fit_damage();
    // changes the rows and selects the last choice when it is still there, nothing when not
    void change_rows(const std::function<void()>& change);
    [[nodiscard]] std::optional<weapon_pick> selected() const;
    // tells the choice and closes
    void take(const std::optional<weapon_pick>& pick);

    // who opens the window
    enum class use { card, card_or_none, search };

    weapon_dialog(const std::shared_ptr<const user_data::loaded_game>& game, const std::shared_ptr<const game_icons>& icons, const std::vector<data_structures::weapon>& weapons,
                  const std::vector<data_structures::skill_threshold>& thresholds, const user_data::owned_list& owned, const user_data::cost_choices& choices,
                  monster_state* monster, const std::optional<weapon_pick>& current, use opened_for, QWidget* parent, const std::optional<user_data::worn_defence>& armor);

public:
    // weapons already limited to the kind and slots of the set, at least one; thresholds are the reached ones; offer_none for a set searched without a weapon;
    // without monster the choice lasts as long as the window; armor as in damage_worker
    weapon_dialog(const std::shared_ptr<const user_data::loaded_game>& game, const std::shared_ptr<const game_icons>& icons, const std::vector<data_structures::weapon>& weapons,
                  const std::vector<data_structures::skill_threshold>& thresholds, const user_data::owned_list& owned, const user_data::cost_choices& choices,
                  monster_state* monster, std::optional<int> current, bool offer_none, QWidget* parent, const std::optional<user_data::worn_defence>& armor = std::nullopt);

    // every weapon without skills, after Blademaster and Gunner; the owner deletes it or it deletes itself when closed
    [[nodiscard]] static weapon_dialog* for_search(const std::shared_ptr<const user_data::loaded_game>& game, const std::shared_ptr<const game_icons>& icons,
                                                   const std::vector<data_structures::weapon>& weapons, const user_data::owned_list& owned, monster_state* monster, const weapon_pick& current,
                                                   QWidget* parent);

Q_SIGNALS:
    // of a card, nothing for no weapon
    void chosen(std::optional<int> weapon_id);
    // of a search
    void chosen_for_search(const weapon_pick& pick);
};

#endif //SETSMITH_WEAPON_DIALOG_H
