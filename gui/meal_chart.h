//
// What every two foods give when they are cooked together, one food by row and the other by column
//

#ifndef SETSMITH_MEAL_CHART_H
#define SETSMITH_MEAL_CHART_H

#include <functional>
#include <map>
#include <utility>
#include <vector>

#include <QPixmap>
#include <QWidget>

#include "reference/meal_row.h"

class meal_chart : public QWidget {
    Q_OBJECT

public:
    using food_drawer = std::function<QPixmap(user_data::food_kind kind, int size, qreal ratio)>;
    using effect_drawer = std::function<QPixmap(user_data::meal_effect effect, int size, qreal ratio)>;

private:
    std::map<std::pair<user_data::food_kind, user_data::food_kind>, const user_data::meal_row*> meals; // both ways round
    std::vector<user_data::meal_row> kept;
    food_drawer draw_food;
    effect_drawer draw_effect;
    int cell_width = 0;
    int head_width = 0; // of the names of the rows, only the icon in a narrow panel
    int line_height = 0; // of an effect, twice as high with the number below its icon
    bool named = true;
    bool stacked = false;

    [[nodiscard]] QRect cell(int row, int column) const;
    [[nodiscard]] int name_width() const;
    [[nodiscard]] int cell_height() const;

protected:
    bool event(QEvent* event) override;
    void paintEvent(QPaintEvent* event) override;

public:
    meal_chart(std::vector<user_data::meal_row> meals, food_drawer draw_food, effect_drawer draw_effect, QWidget* parent);

    void fit(int width);

    // what the pointer reads there, empty for two foods that give nothing
    [[nodiscard]] QString tip_at(const QPoint& at) const;
};

#endif //SETSMITH_MEAL_CHART_H
