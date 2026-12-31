//
// The name of gear or an item and the icon it has everywhere in the window
//

#ifndef SETSMITH_THING_LOOK_H
#define SETSMITH_THING_LOOK_H

#include <functional>
#include <memory>

#include <QPixmap>
#include <QString>

#include "search_session/loaded_game.h"
#include "shown_gear.h"

class game_icons;

class thing_look {
private:
    QString name;
    std::function<QPixmap(int size, qreal ratio)> icon;

public:
    // icons may not be null, the thing has to be in the game data
    thing_look(const user_data::loaded_game& game, const std::shared_ptr<const game_icons>& icons, const shown_thing& thing);

    thing_look(QString name, std::function<QPixmap(int size, qreal ratio)> icon) : name(std::move(name)), icon(std::move(icon)) {
    }

    [[nodiscard]] const QString& get_name() const {
        return name;
    }

    // the game has no picture of some
    [[nodiscard]] bool has_icon() const {
        return icon != nullptr;
    }

    // only with an icon
    [[nodiscard]] QPixmap draw(const int size, const qreal ratio) const {
        return icon(size, ratio);
    }
};

#endif //SETSMITH_THING_LOOK_H
