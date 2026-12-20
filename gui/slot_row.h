#ifndef SETSMITH_SLOT_ROW_H
#define SETSMITH_SLOT_ROW_H

#include <memory>
#include <vector>

#include <QColor>
#include <QWidget>

#include "game_icons.h"
#include "search_session/loaded_game.h"

// the colour of every slot the decorations take, a decoration of size n takes n slots in a row
[[nodiscard]] std::vector<QColor> slot_colours(const std::vector<int>& jewels, const user_data::loaded_game& game);

// the slots of one piece or the weapon: the taken ones as the game's decoration icon in its colour, the free ones as circles
class slot_row : public QWidget {
private:
    int total;
    std::vector<QColor> filled;
    std::shared_ptr<const game_icons> icons;
    static constexpr int STEP = 16;

protected:
    void paintEvent(QPaintEvent* event) override;

public:
    slot_row(int total, std::vector<QColor> filled, std::shared_ptr<const game_icons> icons, QWidget* parent);

    [[nodiscard]] const std::vector<QColor>& get_filled() const {
        return filled;
    }
};

#endif //SETSMITH_SLOT_ROW_H
