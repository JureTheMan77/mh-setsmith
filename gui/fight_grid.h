//
// Every monster and how far its fights are, a click puts a waiting one before the others.
//

#ifndef SETSMITH_FIGHT_GRID_H
#define SETSMITH_FIGHT_GRID_H

#include <map>
#include <memory>
#include <string>

#include <QSize>
#include <QWidget>

#include "damage/monster_list.h"
#include "fight_view.h"
#include "game_icons.h"

class QScrollArea;
class flow_layout;
class monster_tile;

class fight_grid : public QWidget {
    Q_OBJECT

private:
    QWidget* note;
    QScrollArea* scroll;
    QWidget* tiles_area = nullptr;
    flow_layout* rows = nullptr;
    std::map<std::string, monster_tile*> tiles;

    int whole_height = 0; // of all the rows

    // as many tiles in a row as fit
    void fit();

protected:
    void resizeEvent(QResizeEvent* event) override;
    void showEvent(QShowEvent* event) override;
    // the height of the window counts too
    bool eventFilter(QObject* watched, QEvent* event) override;

public:
    explicit fight_grid(QWidget* parent = nullptr);

    void set_monsters(const user_data::monster_list& monsters, const std::shared_ptr<const game_icons>& icons);
    // no more of the window than the sets can spare, and less when it is low
    [[nodiscard]] QSize sizeHint() const override;
    [[nodiscard]] QSize minimumSizeHint() const override;

    void show_view(const user_data::monster_list& monsters, const fight_view& view);

Q_SIGNALS:
    void clicked(const std::string& monster);
};

#endif //SETSMITH_FIGHT_GRID_H
