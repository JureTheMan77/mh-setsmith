//
// The cost part of an open card: money, materials and upgrade, with the By piece table.
//

#ifndef SETSMITH_COST_SECTION_H
#define SETSMITH_COST_SECTION_H

#include <memory>
#include <optional>

#include <QString>
#include <QWidget>

#include "data_structures/armor_set.h"
#include "data_structures/bowgun_state.h"
#include "user_data/cost_choices.h"
#include "user_data/cost_row_kind.h"
#include "user_data/cost_way.h"
#include "search_session/set_cost.h"
#include "search_session/loaded_game.h"

class QVBoxLayout;
class game_icons;
class owned_state;

class cost_section : public QWidget {
    Q_OBJECT

private:
    data_structures::armor_set set;
    std::shared_ptr<const user_data::loaded_game> game;
    std::shared_ptr<const game_icons> icons;
    std::optional<int> weapon_id;
    bool male;
    // nothing means the hunter has nothing and the Have boxes are off
    owned_state* owned;
    // the ways the player chose, while the card lives
    user_data::cost_choices choices;
    // the last computed cost, nothing when it was unknown
    std::optional<user_data::set_cost> last;
    bool table_open = false;
    // a goal card keeps the ways of every weapon, as its file does
    bool keep_weapon_ways = false;
    QVBoxLayout* layout = nullptr;
    QWidget* content = nullptr;
    QString text;

    // puts the new part in place of the old one
    void put(QWidget* fresh, const QString& fresh_text);

public:
    // choices are the ways a goal brings along
    cost_section(data_structures::armor_set set, std::shared_ptr<const user_data::loaded_game> game, std::shared_ptr<const game_icons> icons,
                 std::optional<int> weapon_id, bool male, owned_state* owned,
                 user_data::cost_choices choices = {}, QWidget* parent = nullptr);

    // computes the cost again and draws it
    void refresh();

    [[nodiscard]] std::optional<int> get_weapon_id() const {
        return weapon_id;
    }

    [[nodiscard]] const std::optional<user_data::set_cost>& get_cost() const {
        return last;
    }

    [[nodiscard]] const user_data::cost_choices& get_choices() const {
        return choices;
    }

    void choose_way(user_data::cost_row_kind kind, int id, const user_data::cost_way& way);
    void keep_ways_of_other_weapons() {
        keep_weapon_ways = true;
    }

    // forgets the way and the bowgun target of the weapon before, unless they are kept
    void choose_weapon(std::optional<int> id);
    void choose_bowgun_target(int id, const data_structures::bowgun_state& target);
    // icons of the items with have/need, as in the section
    [[nodiscard]] static QWidget* materials_area(const std::vector<user_data::material_need>& materials, const std::shared_ptr<const user_data::loaded_game>& game,
                                                 const std::shared_ptr<const game_icons>& icons, owned_state* owned, QWidget* parent);
    // the section in lines, for the tests
    [[nodiscard]] const QString& get_text() const {
        return text;
    }
Q_SIGNALS:
    // after every computation, also when the cost is unknown
    void computed();
    // the player chose, before the cost is computed again
    void way_chosen(user_data::cost_row_kind kind, int id, const user_data::cost_way& way);
    void weapon_chosen(std::optional<int> weapon_id);
    void bowgun_target_chosen(int weapon_id, const data_structures::bowgun_state& target);
};

#endif //SETSMITH_COST_SECTION_H
