//
// A material or another item in the reference: how it is combined and what it is used for
//

#ifndef SETSMITH_ITEM_DETAILS_H
#define SETSMITH_ITEM_DETAILS_H

#include <memory>

#include "thing_details.h"

class item_details : public thing_details {
    Q_OBJECT

private:
    void add_combinations(int item);
    void add_uses(int item);

public:
    item_details(std::shared_ptr<const reference_data> data, int item, QWidget* parent);
};

#endif //SETSMITH_ITEM_DETAILS_H
