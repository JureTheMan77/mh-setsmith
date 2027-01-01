//
// The panel of something that is an item: also where it is obtained
//

#ifndef SETSMITH_SOURCED_DETAILS_H
#define SETSMITH_SOURCED_DETAILS_H

#include <vector>

#include "condition_line.h"
#include "mapped_details.h"

class sourced_details : public mapped_details {
    Q_OBJECT

private:
    struct source_line {
        QString name;
        std::vector<condition_line> notes; // never empty
        table_cell chance; // or the price
        bool is_price = false;
    };

    // what somebody outside of the quests asks for it
    [[nodiscard]] source_line vendor_line_of(int item, const user_data::material_source& source) const;
    [[nodiscard]] source_line line_of(int item, const user_data::material_source& source) const;

protected:
    using mapped_details::mapped_details;

    // under their heading, which is there without any too
    void add_sources(int item, user_data::rank_filter filter);
};

#endif //SETSMITH_SOURCED_DETAILS_H
