//
// What the game says of its items and gear.
//

#ifndef MHFU_APP_DESCRIPTION_BOOK_H
#define MHFU_APP_DESCRIPTION_BOOK_H

#include <map>
#include <string>

#include "common/sqlite_database.h"
#include "gear_ref.h"

namespace user_data {
    class description_book {
    private:
        //// these fields cannot be changed
        std::map<gear_ref, std::string> gear;
        std::map<int, std::string> items;
        ////

    public:
        description_book() = default;

        [[nodiscard]] static description_book load(const common::sqlite_database& database);

        // empty for what the data does not have
        [[nodiscard]] const std::string& of(const gear_ref& one) const;
        [[nodiscard]] const std::string& of_item(int item_id) const;
    };
} // user_data

#endif //MHFU_APP_DESCRIPTION_BOOK_H
