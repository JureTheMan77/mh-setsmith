//
// A label with the icon of an item before it, in a tooltip
//

#ifndef SETSMITH_NAMED_ITEM_H
#define SETSMITH_NAMED_ITEM_H

#include <memory>
#include <string>

#include <QWidget>

#include "search_session/loaded_game.h"

class QLabel;
class game_icons;

class named_item : public QWidget {
    Q_OBJECT

public:
    // item is its name in the game, one the game does not have stands without an icon; icons may not be null, the label is taken over
    named_item(const user_data::loaded_game& game, const std::shared_ptr<const game_icons>& icons, const std::string& item, QLabel* label, QWidget* parent);
};

#endif //SETSMITH_NAMED_ITEM_H
