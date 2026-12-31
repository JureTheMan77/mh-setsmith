//
// A material or another item in the reference: where it comes from, how it is combined and what it is used for
//

#ifndef SETSMITH_ITEM_DETAILS_H
#define SETSMITH_ITEM_DETAILS_H

#include <memory>

#include "sourced_details.h"

class item_details : public sourced_details {
    Q_OBJECT

private:
    // where it is gathered and who gives it
    void add_map(int item, user_data::rank_filter filter);
    void add_combinations(int item);
    void add_uses(int item);

public:
    item_details(std::shared_ptr<const reference_data> data, int item, user_data::rank_filter filter, QWidget* parent, const zone_view& view = {});
};

#endif //SETSMITH_ITEM_DETAILS_H
