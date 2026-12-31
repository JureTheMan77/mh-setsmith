//
// A shop, Trenya, the farm, the kitchen or the villagers in the reference
//

#ifndef SETSMITH_VENDOR_DETAILS_H
#define SETSMITH_VENDOR_DETAILS_H

#include <functional>
#include <memory>
#include <optional>
#include <vector>

#include <QStringList>

#include "column_pair.h"
#include "reference/unlock_rule.h"
#include "reference/vendor.h"
#include "thing_details.h"
#include "vendor_choices.h"

class detail_choice;

class vendor_details : public thing_details {
    Q_OBJECT

private:
    vendor_choices choices;
    // what a choice changes
    QWidget* chosen = nullptr;
    QVBoxLayout* chosen_rows = nullptr;
    std::optional<column_pair> columns;
    int room = 0;

    [[nodiscard]] const user_data::vendor_book& vendors() const {
        return get_data().get_book().get_vendors();
    }

    // the cells, then what it takes, a further line for a second quest
    void add_conditional_row(link_table* table, const std::vector<table_cell>& cells, const std::optional<user_data::unlock_rule>& after);
    detail_choice* add_choice(QBoxLayout* to, const char* name, const QStringList& texts, int current);
    // an empty place for what the choice changes
    void start_chosen();
    // fills it again with every change
    void on_choice(detail_choice* box, const std::function<void(int)>& keep, void (vendor_details::*fill)());

    void add_shop(user_data::vendor seller);
    void add_gifts();
    void add_trenya();
    void add_farm();
    void add_kitchen();
    void add_hire();
    void fill_trenya();
    void fill_farm();
    void fill_kitchen();

public:
    vendor_details(std::shared_ptr<const reference_data> data, user_data::vendor seller, const vendor_choices& choices, QWidget* parent);

    void fit(int width) override;

Q_SIGNALS:
    void choices_changed(const vendor_choices& choices);
};

#endif //SETSMITH_VENDOR_DETAILS_H
