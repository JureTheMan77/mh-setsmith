//
// Cards beside each other in as many equal columns as the width has room for
//

#ifndef SETSMITH_CARD_GRID_H
#define SETSMITH_CARD_GRID_H

#include <vector>

#include <QWidget>

class QGridLayout;

class card_grid : public QWidget {
    Q_OBJECT

private:
    static constexpr int GAP = 8;

    QGridLayout* grid;
    std::vector<QWidget*> cards;
    int least_width;
    int columns = 0;

public:
    // no card is narrower while there is more than one column
    card_grid(int least_width, QWidget* parent);

    void add(QWidget* card);

    // after the last card and for another width
    void fit(int width);

    [[nodiscard]] int get_columns() const {
        return columns;
    }
};

#endif //SETSMITH_CARD_GRID_H
