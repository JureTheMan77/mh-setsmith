//
// The values of gear as the game has them, one under another
//

#ifndef SETSMITH_GEAR_STATS_H
#define SETSMITH_GEAR_STATS_H

#include <map>
#include <memory>

#include <QStringList>
#include <QWidget>

#include "search_session/gear_ref.h"
#include "search_session/loaded_game.h"
#include "search_session/weapon_attribute.h"

class QGridLayout;
class game_icons;

class gear_stats : public QWidget {
    Q_OBJECT

private:
    std::shared_ptr<const game_icons> icons;
    QGridLayout* grid;
    QStringList lines;

    void add(const QString& name, const QString& value);
    // drawn, text is what it says
    void add(const QString& name, QWidget* value, const QString& text);
    void add_attribute(user_data::weapon_attribute kind, int value);
    void add_slots(int count);
    void add_skills(const user_data::loaded_game& game, const std::map<int, int>& points);
    void add_weapon(const user_data::loaded_game& game, int id);
    void add_piece(const user_data::loaded_game& game, int id);

public:
    // icons may not be null, the gear has to be in the game data
    gear_stats(const user_data::loaded_game& game, std::shared_ptr<const game_icons> icons, const user_data::gear_ref& gear, QWidget* parent);

    // name and value of every row
    [[nodiscard]] const QStringList& text_lines() const {
        return lines;
    }
};

#endif //SETSMITH_GEAR_STATS_H
