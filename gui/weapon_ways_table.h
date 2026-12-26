//
// The ways to the weapon of a card, one in a row. A click or Enter picks one.
//

#ifndef SETSMITH_WEAPON_WAYS_TABLE_H
#define SETSMITH_WEAPON_WAYS_TABLE_H

#include <memory>
#include <optional>
#include <vector>

#include <QTreeWidget>

#include "game_icons.h"
#include "search_session/loaded_game.h"
#include "search_session/weapon_way.h"
#include "user_data/weapon_path.h"

class weapon_ways_table : public QTreeWidget {
    Q_OBJECT

private:
    static constexpr int most_rows = 10;
    std::vector<user_data::weapon_way> ways; // by row
    bool done = false;
    void pick(QTreeWidgetItem* item);
    // no higher than its rows, at most most_rows of them
    void fit_height();

protected:
    // the wheel stays in the table, also at its ends and over its header
    bool event(QEvent* event) override;
    void changeEvent(QEvent* event) override;

public:
    // taken is selected; counts_missing when the hunter's materials are known, otherwise the last column counts all of them
    weapon_ways_table(std::vector<user_data::weapon_way> ways, const std::optional<user_data::weapon_path>& taken, bool counts_missing, const user_data::loaded_game& game,
                      const game_icons& icons, QWidget* parent);
    // with every column in sight
    [[nodiscard]] int needed_width() const;

Q_SIGNALS:
    // once
    void picked(const user_data::weapon_path& path);
};

#endif //SETSMITH_WEAPON_WAYS_TABLE_H
