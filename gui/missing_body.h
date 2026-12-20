//
// The open part of a saved set the game data cannot build: its pieces by name, the missing ones marked
//

#ifndef SETSMITH_MISSING_BODY_H
#define SETSMITH_MISSING_BODY_H

#include <memory>
#include <string>
#include <vector>

#include <QWidget>

#include "game_icons.h"
#include "user_data/saved_set.h"

class missing_body : public QWidget {
    Q_OBJECT

public:
    // top_row stands under the first line
    missing_body(const user_data::saved_set& set, const std::vector<std::string>& missing_names, std::shared_ptr<const game_icons> icons, QWidget* top_row,
                 QWidget* parent);
};

#endif //SETSMITH_MISSING_BODY_H
