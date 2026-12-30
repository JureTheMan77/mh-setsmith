//
// The weapon part of an open card: the tree of the weapon of the set, how to get the one clicked in it and what the whole way costs.
//

#ifndef SETSMITH_WEAPON_SECTION_H
#define SETSMITH_WEAPON_SECTION_H

#include <memory>
#include <optional>
#include <vector>

#include <QString>
#include <QStringList>
#include <QWidget>

#include "data_structures/skill_threshold.h"
#include "data_structures/weapon.h"
#include "search_session/bowgun_upgrade.h"
#include "search_session/cost_row.h"
#include "search_session/loaded_game.h"
#include "search_session/weapon_damage.h"
#include "search_session/weapon_tree_layout.h"
#include "user_data/weapon_path.h"

class QHBoxLayout;
class QLabel;
class QPushButton;
class QScrollArea;
class QVBoxLayout;
class cost_section;
class game_icons;
class owned_state;
class weapon_tree_view;
class weapon_ways_table;

// drawn again after every computation of the cost section, which holds the weapon and the ways, or when shown after one
class weapon_section : public QWidget {
    Q_OBJECT
private:
    cost_section* cost;
    std::shared_ptr<const user_data::loaded_game> game;
    std::shared_ptr<const game_icons> icons;
    // what stands for no weapon, nothing when the search named one
    std::optional<QString> no_weapon;
    std::vector<data_structures::skill_threshold> thresholds;
    user_data::worn_defence armor;
    // what the window offers
    std::vector<data_structures::weapon> offered;
    // nothing means the hunter has nothing and have cannot be written
    owned_state* owned;
    QLabel* chosen = nullptr;
    QPushButton* change = nullptr;
    QHBoxLayout* body = nullptr;
    QScrollArea* scroll = nullptr;
    weapon_tree_view* tree = nullptr;
    QWidget* content = nullptr;
    weapon_ways_table* table = nullptr;
    // the weapon of the tree the player looks at, nothing for the weapon of the set
    std::optional<int> selected;
    QString lines;
    // the table of the ways instead of the materials of the taken one
    bool ways_open = false;
    // a hidden section draws when it is shown
    bool stale = true;
    void show_name();
    void open_dialog();
    void redraw();
    [[nodiscard]] bool is_owned(int weapon_id) const;
    // the name of one weapon of the tree and every way to get it. The lines go to out, as in the next two.
    [[nodiscard]] QVBoxLayout* stage_part(const user_data::weapon_tree_layout& shape, int stage, QStringList& out);
    // the way the card counts with everything it takes, or the ways to pick another from
    [[nodiscard]] QVBoxLayout* total_part(const user_data::cost_row& row, const std::optional<user_data::weapon_path>& path, QStringList& out);
    void set_owned(int weapon_id, bool have);
    void take_owned(int start_id);
    void show_ways(bool open);
    void pick_way(const user_data::weapon_path& path);
    void click_node(int weapon_id);
    // the stage and attachments the bowgun goes to
    [[nodiscard]] QHBoxLayout* mod_row(int weapon_id, const user_data::bowgun_upgrade& refit, QStringList& out);
    // as high as the tree and its scroll bar when it does not fit; without room for both the tree goes while the table is open
    void fit_scroll();

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

public:
    // the window offers weapons of the hunter's kind with at least set_slots, and no weapon when no_weapon says what to call it; thresholds are those the set reaches,
    // armor is the defence of its pieces
    weapon_section(cost_section* cost, std::shared_ptr<const user_data::loaded_game> game, std::shared_ptr<const game_icons> icons, bool blademaster, int set_slots, const std::optional<QString>& no_weapon,
                   const std::vector<data_structures::skill_threshold>& thresholds, const user_data::worn_defence& armor, owned_state* owned, QWidget* parent = nullptr);
    void setVisible(bool visible) override;
    // turns Change off, the window over a card goes with the card
    void keep_weapon();
    // the section in lines, for the tests
    [[nodiscard]] const QString& text() const {
        return lines;
    }
};

#endif //SETSMITH_WEAPON_SECTION_H
