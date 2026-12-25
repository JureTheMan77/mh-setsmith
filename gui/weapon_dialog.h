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
#include "search_session/loaded_game.h"
#include "user_data/cost_choices.h"
#include "user_data/owned_list.h"

class QComboBox;
class QLabel;
class QPushButton;
class QTreeView;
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
    QPushButton* choose = nullptr;
    QLabel* skills = nullptr;
    std::shared_ptr<const game_icons> icons;
    std::vector<data_structures::skill_threshold> thresholds;
    // the last choice of the player, at first the weapon of the card, chosen again whenever it is shown
    std::optional<int> picked;
    // the rows change, what gets selected meanwhile is no choice of the player
    bool rows_change = false;

    void show_class();
    // the elements and statuses the weapons of the class have
    void fill_attributes(data_structures::weapon_class kind);
    void show_attribute();
    // changes the rows and selects the last choice when it is still there, nothing when not
    void change_rows(const std::function<void()>& change);
    [[nodiscard]] std::optional<int> selected() const;
    // tells the choice and closes
    void take(std::optional<int> weapon_id);

public:
    // weapons already limited to the kind and slots of the set, at least one; thresholds are the reached ones; offer_none for a set searched without a weapon
    weapon_dialog(const std::shared_ptr<const user_data::loaded_game>& game, const std::shared_ptr<const game_icons>& icons, const std::vector<data_structures::weapon>& weapons,
                  const std::vector<data_structures::skill_threshold>& thresholds, const user_data::owned_list& owned, const user_data::cost_choices& choices,
                  std::optional<int> current, bool offer_none, QWidget* parent);

Q_SIGNALS:
    // nothing for no weapon
    void chosen(std::optional<int> weapon_id);
};

#endif //SETSMITH_WEAPON_DIALOG_H
