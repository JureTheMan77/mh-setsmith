#include "meal_chart.h"

#include <algorithm>
#include <array>

#include <QPainter>

#include "card_colours.h"
#include "card_parts.h"
#include "vendor_words.h"

using namespace Qt::Literals::StringLiterals;

namespace {
    using user_data::food_kind;

    constexpr std::array FOODS{food_kind::meat, food_kind::vegetable, food_kind::fish, food_kind::bran, food_kind::fruit, food_kind::milk, food_kind::drink};
    constexpr int COUNT = static_cast<int>(FOODS.size());
    constexpr int ICON = 16;
    constexpr int HEAD_ICON = 24;
    constexpr int HEAD_HEIGHT = HEAD_ICON + 8;
    constexpr int LINE = 18;
    constexpr int CELL_EDGE = 8; // above and below two effects
    constexpr int GAP = 3;
    constexpr int CORNER = 4;
    constexpr int MOST_CELL = 84;
}

meal_chart::meal_chart(std::vector<user_data::meal_row> meals_arg, food_drawer draw_food, effect_drawer draw_effect, food_teller tell_food, meal_teller tell_meal, QWidget* parent)
    : QWidget(parent), kept(std::move(meals_arg)), draw_food(std::move(draw_food)), draw_effect(std::move(draw_effect)), tell_food(std::move(tell_food)), tell_meal(std::move(tell_meal)) {
    for (const user_data::meal_row& meal : kept) {
        meals[{meal.get_first(), meal.get_second()}] = &meal;
        meals[{meal.get_second(), meal.get_first()}] = &meal;
    }
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    fit(name_width() + COUNT * MOST_CELL);
}

int meal_chart::name_width() const {
    int widest = 0;
    for (const food_kind food : FOODS) {
        widest = std::max(widest, fontMetrics().horizontalAdvance(vendor_words::food_name(food)));
    }
    return HEAD_ICON + 6 + widest + 10;
}

void meal_chart::fit(const int width) {
    const int bare = HEAD_ICON + 6;
    // the names give way first
    named = (width - name_width()) / COUNT >= MOST_CELL * 2 / 3;
    head_width = named ? name_width() : bare;
    cell_width = std::clamp((width - head_width) / COUNT, ICON + 2 * GAP, MOST_CELL);
    stacked = cell_width - GAP < ICON + 2 + fontMetrics().horizontalAdvance(card_parts::signed_number(-50)) + 2;
    line_height = stacked ? ICON + fontMetrics().height() : LINE;
    setFixedSize(head_width + COUNT * cell_width, HEAD_HEIGHT + COUNT * cell_height());
    update();
}

int meal_chart::cell_height() const {
    return 2 * line_height + CELL_EDGE;
}

QRect meal_chart::cell(const int row, const int column) const {
    return {head_width + column * cell_width, HEAD_HEIGHT + row * cell_height(), cell_width - GAP, cell_height() - GAP};
}

std::optional<std::pair<shown_sheet, QRect>> meal_chart::sheet_at(const QPoint& at) const {
    for (int row = 0; row < COUNT; row++) {
        const food_kind food = FOODS.at(static_cast<std::size_t>(row));
        const QRect beside(0, cell(row, 0).top(), head_width - GAP, cell(row, 0).height());
        const QRect above(cell(0, row).left(), 0, cell(0, row).width(), HEAD_HEIGHT - GAP);
        for (const QRect& head : {beside, above}) {
            if (head.contains(at)) {
                return std::pair(tell_food(food), head);
            }
        }
        for (int column = 0; column < COUNT; column++) {
            if (!cell(row, column).contains(at)) {
                continue;
            }
            const auto found = meals.find({food, FOODS.at(static_cast<std::size_t>(column))});
            return found != meals.end() ? std::optional(std::pair(tell_meal(*found->second, food), cell(row, column))) : std::nullopt;
        }
    }
    return std::nullopt;
}

void meal_chart::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    const qreal ratio = devicePixelRatioF();
    const QColor window = palette().color(QPalette::Window);
    const QColor text = palette().color(QPalette::WindowText);
    for (int number = 0; number < COUNT; number++) {
        const food_kind food = FOODS.at(static_cast<std::size_t>(number));
        const QPixmap icon = draw_food(food, HEAD_ICON, ratio);
        const QRect above = cell(0, number);
        painter.drawPixmap(above.left() + (above.width() - HEAD_ICON) / 2, 2, icon);
        const QRect beside = cell(number, 0);
        painter.drawPixmap(0, beside.top() + (beside.height() - HEAD_ICON) / 2, icon);
        if (named) {
            painter.setPen(text);
            painter.drawText(QRect(HEAD_ICON + 6, beside.top(), head_width - HEAD_ICON - 6, beside.height()), Qt::AlignLeft | Qt::AlignVCenter, vendor_words::food_name(food));
        }
    }
    for (int row = 0; row < COUNT; row++) {
        for (int column = 0; column < COUNT; column++) {
            const QRect place = cell(row, column);
            const auto found = meals.find({FOODS.at(static_cast<std::size_t>(row)), FOODS.at(static_cast<std::size_t>(column))});
            painter.setPen(Qt::NoPen);
            painter.setBrush(blended(window, text, found != meals.end() ? CARD_HOVER_TINT : CARD_TINT / 2));
            painter.drawRoundedRect(place, CORNER, CORNER);
            if (found == meals.end()) {
                continue;
            }
            const auto& effects = found->second->get_effects();
            int top = place.top() + (place.height() - static_cast<int>(effects.size()) * line_height) / 2;
            for (const auto& [effect, value] : effects) {
                const QString number = card_parts::signed_number(value);
                const QColor colour = value < 0 ? bad_colour(palette()) : good_colour(palette());
                if (stacked) {
                    painter.drawPixmap(place.left() + (place.width() - ICON) / 2, top, draw_effect(effect, ICON, ratio));
                    painter.setPen(colour);
                    painter.drawText(QRect(place.left(), top + ICON, place.width(), line_height - ICON), Qt::AlignCenter, number);
                    top += line_height;
                    continue;
                }
                const int wide = ICON + 2 + fontMetrics().horizontalAdvance(number);
                const int left = place.left() + std::max(0, (place.width() - wide) / 2);
                painter.drawPixmap(left, top + (LINE - ICON) / 2, draw_effect(effect, ICON, ratio));
                painter.setPen(colour);
                painter.drawText(QRect(left + ICON + 2, top, place.right() - left - ICON, LINE), Qt::AlignLeft | Qt::AlignVCenter, number);
                top += line_height;
            }
        }
    }
}
