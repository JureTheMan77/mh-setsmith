//
// The recipes of the smithy by gear, and the gear each key material shows. Weapon upgrades are not in it.
//

#ifndef MHFU_APP_SMITHY_BOOK_H
#define MHFU_APP_SMITHY_BOOK_H

#include <map>
#include <vector>

#include "common/sqlite_database.h"
#include "gear_ref.h"
#include "smithy_recipe.h"

namespace user_data {
    class smithy_book {
    private:
        //// these fields cannot be changed
        std::map<gear_ref, std::vector<smithy_recipe>> recipes;
        std::map<int, std::vector<gear_ref>> gear_by_key; // item id -> gear
        ////

    public:
        smithy_book() = default;

        [[nodiscard]] static smithy_book load(const common::sqlite_database& database);

        // empty for gear without a recipe
        [[nodiscard]] const std::vector<smithy_recipe>& recipes_of(const gear_ref& gear) const;

        // each gear once: pieces, weapons, decorations, by name within; empty for an item that is no key material
        [[nodiscard]] const std::vector<gear_ref>& key_for(int item_id) const;
    };
} // user_data

#endif //MHFU_APP_SMITHY_BOOK_H
