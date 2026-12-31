//
// What the user chose on the panels of the vendors, by the place in each list
//

#ifndef SETSMITH_VENDOR_CHOICES_H
#define SETSMITH_VENDOR_CHOICES_H

#include <optional>

struct vendor_choices {
    int trenya_place = 0;
    int trenya_cost = 0;
    // the last one unless the user chose another
    std::optional<int> farm_stage;
    std::optional<int> cooks;
};

#endif //SETSMITH_VENDOR_CHOICES_H
