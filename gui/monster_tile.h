//
// One monster of the grid: in colour when its fights are done, grey while it waits, framed while it runs or when it failed.
//

#ifndef SETSMITH_MONSTER_TILE_H
#define SETSMITH_MONSTER_TILE_H

#include <memory>

#include <QAbstractButton>
#include <QPixmap>
#include <QString>

#include "game_icons.h"

class monster_tile : public QAbstractButton {
    Q_OBJECT

public:
    enum class status { done, running, waiting, failed };

private:
    std::shared_ptr<const game_icons> icons;
    int icon;
    status now = status::done;
    double share = 0; // of the fights of the one that runs
    int width_in_row;

    [[nodiscard]] QPixmap picture() const;

protected:
    void paintEvent(QPaintEvent* event) override;

public:
    monster_tile(const QString& name, int icon, std::shared_ptr<const game_icons> icons, QWidget* parent);

    // why is for the tooltip of one that failed
    void show_status(status wanted, double done = 0, const QString& why = {});

    [[nodiscard]] status get_status() const {
        return now;
    }

    // room for the longest word of a name
    [[nodiscard]] int least_width() const;
    // the row gives every tile the same width
    void set_width(int width);

    [[nodiscard]] QSize sizeHint() const override;
};

#endif //SETSMITH_MONSTER_TILE_H
