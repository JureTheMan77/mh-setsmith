//
// The icon and the name of a weapon at the top of a tooltip
//

#ifndef SETSMITH_WEAPON_TITLE_H
#define SETSMITH_WEAPON_TITLE_H

#include <memory>

#include <QString>
#include <QWidget>

#include "search_session/loaded_game.h"

class game_icons;

class weapon_title : public QWidget {
    Q_OBJECT

private:
    QString name;

public:
    // icons may not be null
    weapon_title(const user_data::loaded_game& game, const std::shared_ptr<const game_icons>& icons, int weapon_id, QWidget* parent);

    [[nodiscard]] const QString& get_name() const {
        return name;
    }
};

#endif //SETSMITH_WEAPON_TITLE_H
