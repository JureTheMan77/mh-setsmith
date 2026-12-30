//
// The two rows of an open card about its weapon, with the skills of the set
//

#ifndef SETSMITH_WEAPON_FACTS_H
#define SETSMITH_WEAPON_FACTS_H

#include <memory>
#include <optional>
#include <vector>

#include <QString>

#include "game_icons.h"
#include "search_session/weapon_damage.h"
#include "search_session/weapon_in_set.h"
#include "shown_gear.h"

class QGridLayout;
class QLabel;
class QWidget;

class weapon_facts {
private:
    std::shared_ptr<const game_icons> icons;
    QGridLayout* grid;
    int first_row;
    QWidget* parent;
    // the names of the rows and their values, made anew for every weapon
    std::vector<QWidget*> cells;

    void add_row(const QString& name, QWidget* values);

public:
    // takes this and the next row of the grid, the names stand in its first column
    weapon_facts(std::shared_ptr<const game_icons> icons, QGridLayout* grid, int first_row, QWidget* parent);

    // a value better than without the skills is green, a worse one red
    // stage is of a bowgun, counted from 0, the songs are of a hunting horn
    // the damage is nothing while it is counted
    // the damage is left out while the fights of the monster are missing
    void show(int id, const user_data::weapon_in_set& weapon, const user_data::weapon_damage* damage, const user_data::target& monster, std::optional<int> stage = std::nullopt,
              const std::optional<shown_songs>& songs = std::nullopt);
    // no weapon, no rows
    void clear();
};

#endif //SETSMITH_WEAPON_FACTS_H
