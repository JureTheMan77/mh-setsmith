//
// A material or another item in the reference: where it comes from, how it is combined and what it is used for
//

#ifndef SETSMITH_ITEM_DETAILS_H
#define SETSMITH_ITEM_DETAILS_H

#include <memory>
#include <vector>

#include "condition_line.h"
#include "thing_details.h"

class item_details : public thing_details {
    Q_OBJECT

private:
    struct source_line {
        QString name;
        std::vector<condition_line> notes; // never empty
        QString chance;
    };

    // what somebody outside of the quests asks for it
    [[nodiscard]] source_line vendor_line_of(int item, const user_data::material_source& source) const;
    [[nodiscard]] source_line line_of(int item, const user_data::material_source& source) const;
    void add_sources(int item, user_data::rank_filter filter);
    void add_combinations(int item);
    void add_uses(int item);

public:
    item_details(std::shared_ptr<const reference_data> data, int item, user_data::rank_filter filter, QWidget* parent);
};

#endif //SETSMITH_ITEM_DETAILS_H
