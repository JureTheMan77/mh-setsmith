//
// What every two foods give when they are cooked together, one food by row and the other by column
//

#ifndef SETSMITH_MEAL_CHART_H
#define SETSMITH_MEAL_CHART_H

#include <functional>
#include <map>
#include <optional>
#include <utility>
#include <vector>

#include <QPixmap>
#include <QWidget>

#include "reference/meal_row.h"
#include "sheet_source.h"

class meal_chart : public QWidget, public sheet_source {
    Q_OBJECT

public:
    using food_drawer = std::function<QPixmap(user_data::food_kind kind, int size, qreal ratio)>;
    using effect_drawer = std::function<QPixmap(user_data::meal_effect effect, int size, qreal ratio)>;
    using food_teller = std::function<shown_sheet(user_data::food_kind food)>;
    // the food of the row stands first
    using meal_teller = std::function<shown_sheet(const user_data::meal_row& meal, user_data::food_kind first)>;

private:
    std::map<std::pair<user_data::food_kind, user_data::food_kind>, const user_data::meal_row*> meals; // both ways round
    std::vector<user_data::meal_row> kept;
    food_drawer draw_food;
    effect_drawer draw_effect;
    food_teller tell_food;
    meal_teller tell_meal;
    int cell_width = 0;
    int head_width = 0; // of the names of the rows, only the icon in a narrow panel
    int line_height = 0; // of an effect, twice as high with the number below its icon
    bool named = true;
    bool stacked = false;

    [[nodiscard]] QRect cell(int row, int column) const;
    [[nodiscard]] int name_width() const;
    [[nodiscard]] int cell_height() const;

protected:
    void paintEvent(QPaintEvent* event) override;

public:
    meal_chart(std::vector<user_data::meal_row> meals, food_drawer draw_food, effect_drawer draw_effect, food_teller tell_food, meal_teller tell_meal, QWidget* parent);

    void fit(int width);

    // of two foods that give something and of the names on the edges
    [[nodiscard]] std::optional<std::pair<shown_sheet, QRect>> sheet_at(const QPoint& at) const override;
};

#endif //SETSMITH_MEAL_CHART_H
