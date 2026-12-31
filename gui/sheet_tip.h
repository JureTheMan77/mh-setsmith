//
// The tooltip that shows a sheet
//

#ifndef SETSMITH_SHEET_TIP_H
#define SETSMITH_SHEET_TIP_H

#include <memory>

#include "search_session/loaded_game.h"
#include "shown_sheet.h"
#include "tip_window.h"

class game_icons;

class sheet_tip : public tip_window {
    Q_OBJECT

private:
    std::shared_ptr<const user_data::loaded_game> game;
    std::shared_ptr<const game_icons> icons;

    [[nodiscard]] QWidget* icon_label(const sheet_icon& icon, int size);
    void add_heads(const std::vector<sheet_line>& heads);
    void add_part(const sheet_part& part);
    void add_told(const QString& told);

public:
    // the game may be null, then an item has no icon
    sheet_tip(const shown_sheet& sheet, std::shared_ptr<const user_data::loaded_game> game, std::shared_ptr<const game_icons> icons, QWidget* parent);
};

#endif //SETSMITH_SHEET_TIP_H
