//
// What the user chose on the panels of the vendors, by the place in each list
//

#ifndef SETSMITH_VENDOR_CHOICES_H
#define SETSMITH_VENDOR_CHOICES_H

#include <optional>

struct vendor_choices {
    // the last one unless the user chose another
    std::optional<int> farm_stage;
    std::optional<int> cooks;
};

#endif //SETSMITH_VENDOR_CHOICES_H
