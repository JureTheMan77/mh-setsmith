//
// A set the search found: leave out buttons, the Left out badge and Save Set on the open card
//

#ifndef SETSMITH_FOUND_CARD_H
#define SETSMITH_FOUND_CARD_H

#include <memory>
#include <string>
#include <vector>

#include "card_set.h"
#include "data_structures/armor_set.h"
#include "game_icons.h"
#include "search_session/loaded_game.h"
#include "set_card.h"
#include "user_data/goal_content.h"

class QLabel;
class QLineEdit;
class QPushButton;
class exclusion_list;
class goal_state;
class owned_state;
class reason_line;
class set_body;

class found_card : public set_card {
    Q_OBJECT

private:
    card_set content;
    std::shared_ptr<const user_data::loaded_game> game;
    std::shared_ptr<const game_icons> icons;
    exclusion_list* exclusions;
    // nothing: the hunter has nothing and the Have boxes are off
    owned_state* owned;
    // nothing or a list without a file: no Save Set
    goal_state* goals;
    std::vector<std::string> piece_names;
    // on the icons of the pieces, in the order of the names
    std::vector<QLabel*> locks;
    std::vector<std::string> decoration_names;
    // the skills in the header, hidden while the open card lists them below
    std::vector<QLabel*> skill_chips;
    QLabel* defence = nullptr;
    QLabel* left_out_badge = nullptr;
    set_body* built = nullptr;
    // made with the body, which holds the cost it saves
    QPushButton* save_button = nullptr;
    QLineEdit* save_name = nullptr; // empty takes the name it suggests
    reason_line* save_reason = nullptr;
    bool weapon_kept = false;

    void build_header();
    void show_exclusions();
    void show_locks();
    // the open card as a goal, with its weapon and ways now
    [[nodiscard]] user_data::goal_content current_content() const;
    // Save set or Saved
    void show_saved();

protected:
    [[nodiscard]] QWidget* build_body() override;
    void body_built() override;
    void toggled() override;

public:
    // weapon_name is empty when the search named no weapon; extra_thresholds are the desired ones shown in green, as skills added to the search
    found_card(const data_structures::armor_set& set, std::shared_ptr<const user_data::loaded_game> game, std::shared_ptr<const game_icons> icons,
               const std::vector<std::string>& desired_thresholds, const std::string& weapon_name, bool blademaster, bool male, exclusion_list* exclusions,
               owned_state* owned = nullptr, goal_state* goals = nullptr, const std::vector<std::string>& extra_thresholds = {}, QWidget* parent = nullptr);
    // before the first opening: the weapon cannot be changed, for a card that is about to be replaced
    void keep_weapon() {
        weapon_kept = true;
    }
};

#endif //SETSMITH_FOUND_CARD_H
