//
// A shop, Trenya, the farm, the kitchen or the villagers in the reference
//

#ifndef SETSMITH_VENDOR_DETAILS_H
#define SETSMITH_VENDOR_DETAILS_H

#include <functional>
#include <memory>
#include <optional>
#include <vector>

#include <QPixmap>
#include <QStringList>

#include "even_blocks.h"
#include "condition_line.h"
#include "reference/vendor.h"
#include "thing_details.h"
#include "vendor_choices.h"

class card_grid;
class detail_choice;
class info_card;
class meal_chart;

class vendor_details : public thing_details {
    Q_OBJECT

private:
    vendor_choices choices;
    // what a choice changes
    QWidget* chosen = nullptr;
    QVBoxLayout* chosen_rows = nullptr;
    std::optional<even_blocks> columns;
    std::vector<card_grid*> grids; // of all of the panel
    std::vector<card_grid*> chosen_grids; // of what the choice changes
    meal_chart* chart = nullptr;
    int room = 0;

    [[nodiscard]] const user_data::vendor_book& vendors() const {
        return get_data().get_book().get_vendors();
    }

    // the cells, then what it takes, a further line for a second quest
    void add_conditional_row(link_table* table, const std::vector<table_cell>& cells, const std::vector<condition_line>& conditions);
    detail_choice* add_choice(QBoxLayout* to, const char* name, const QStringList& texts, int current);
    // an empty place for what the choice changes
    void start_chosen();
    // fills it again with every change
    void on_choice(detail_choice* box, const std::function<void(int)>& keep, void (vendor_details::*fill)());

    void add_shop(user_data::vendor seller);
    // what the granny has in which of her offers
    void add_offers();
    void add_gifts();
    // the picture of an item with this name
    [[nodiscard]] QPixmap draw_item(const std::string& name, int size, qreal ratio) const;
    [[nodiscard]] QWidget* item_icon(const std::string& name, int size);
    [[nodiscard]] info_card* new_card(card_grid* to);
    // a large value over what it is
    void add_tile(card_grid* to, const QString& value, const QString& words);
    void add_card_title(QBoxLayout* to, const QString& words);
    void fit_chosen();
    void add_ingredients(const user_data::kitchen_table& cooked);
    void add_trenya();
    // the rows of one place, a column for each price
    void add_trenya_place(link_table* table, int place, const std::vector<int>& costs);
    void add_farm();
    void add_kitchen();
    void add_hire();
    void fill_farm();
    void fill_kitchen();

public:
    vendor_details(std::shared_ptr<const reference_data> data, user_data::vendor seller, const vendor_choices& choices, QWidget* parent);

    void fit(int width) override;

Q_SIGNALS:
    void choices_changed(const vendor_choices& choices);
};

#endif //SETSMITH_VENDOR_DETAILS_H
