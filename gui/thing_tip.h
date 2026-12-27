//
// The tip over gear with its values and recipes, and over an item with what it is made of and what it is for
//

#ifndef SETSMITH_THING_TIP_H
#define SETSMITH_THING_TIP_H

#include <memory>
#include <optional>
#include <set>
#include <vector>

#include <QString>

#include "search_session/loaded_game.h"
#include "shown_gear.h"
#include "tip_window.h"
#include "user_data/owned_list.h"

class QBoxLayout;
class QGridLayout;
class game_icons;

class thing_tip : public tip_window {
    Q_OBJECT

private:
    std::shared_ptr<const user_data::loaded_game> game;
    std::shared_ptr<const game_icons> icons;
    std::optional<std::set<int>> obtained;

    // icon and name
    [[nodiscard]] QWidget* entry(const shown_thing& thing, const QString& more = QString());
    void add_heading(QBoxLayout* to, const QString& text);
    void add_description(const QString& text);

    void add_gear(const user_data::gear_ref& gear, const user_data::owned_list& owned);
    void add_recipe(QBoxLayout* to, const user_data::smithy_recipe& recipe, const user_data::owned_list& owned);
    void add_materials(QBoxLayout* to, const std::vector<data_structures::material_amount>& materials, const std::vector<int>& keys);
    // the stone a weapon is drawn from, or what a stone gives
    void add_draws(QBoxLayout* to, const shown_thing& thing);

    void add_item(int item, const QSize& room);
    void add_combinations(int item);
    void add_uses(int item);
    void add_key_for(const std::vector<user_data::gear_ref>& gear, const QSize& room);

public:
    // room is the size of the screen, a long list takes as many columns as it needs to fit; note is the last line, may be empty
    thing_tip(std::shared_ptr<const user_data::loaded_game> game, std::shared_ptr<const game_icons> icons, const shown_thing& thing, const user_data::owned_list& owned,
              const QString& note, const QSize& room, QWidget* parent);

    // false for what the game data does not have
    [[nodiscard]] static bool tells_of(const user_data::loaded_game& game, const shown_thing& thing);
};

#endif //SETSMITH_THING_TIP_H
