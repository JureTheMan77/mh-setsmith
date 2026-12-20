//
// A saved set of a search that the current game data cannot build, its missing names marked
//

#ifndef SETSMITH_MISSING_CARD_H
#define SETSMITH_MISSING_CARD_H

#include <memory>
#include <string>
#include <vector>

#include "game_icons.h"
#include "set_card.h"
#include "user_data/missing_name.h"
#include "user_data/saved_set.h"

class missing_card : public set_card {
    Q_OBJECT

private:
    user_data::saved_set set;
    std::vector<std::string> missing_names;
    std::shared_ptr<const game_icons> icons;

protected:
    [[nodiscard]] QWidget* build_body() override;

public:
    // missing holds the names of the whole search
    missing_card(const user_data::saved_set& set, const std::vector<user_data::missing_name>& missing, std::shared_ptr<const game_icons> icons = game_icons::none(),
                 QWidget* parent = nullptr);
};

#endif //SETSMITH_MISSING_CARD_H
