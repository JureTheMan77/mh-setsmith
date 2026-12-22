//
// The By piece table of a card: each piece, missing jewel and the weapon with its way and price.
//

#ifndef SETSMITH_COST_TABLE_H
#define SETSMITH_COST_TABLE_H

#include <functional>
#include <memory>

#include <QStringList>
#include <QWidget>

#include "search_session/cost_row.h"
#include "user_data/cost_way.h"
#include "search_session/loaded_game.h"
#include "search_session/set_cost.h"

#include "material_item.h"

class game_icons;

class cost_table : public QWidget {
    Q_OBJECT

public:
    using way_chosen = std::function<void(const user_data::cost_row& row, const user_data::cost_way& way)>;
    using have_changed = std::function<void(const user_data::cost_row& row, bool have)>;

private:
    QStringList lines;

public:
    // without the functions the Have boxes and the counts cannot be changed, the game draws the item icons
    cost_table(const user_data::set_cost& cost, const std::shared_ptr<const user_data::loaded_game>& game, const std::shared_ptr<const game_icons>& icons, way_chosen on_way,
               have_changed on_have, const count_changed& on_material, const count_changed& on_decoration,
               QWidget* parent = nullptr);

    // a line per row, for the tests
    [[nodiscard]] const QStringList& text_lines() const {
        return lines;
    }
};

#endif //SETSMITH_COST_TABLE_H
