//
// The recipes and weapon upgrades of the smithy by gear, and the gear by its materials.
//

#ifndef MHFU_APP_SMITHY_BOOK_H
#define MHFU_APP_SMITHY_BOOK_H

#include <map>
#include <optional>
#include <vector>

#include "common/sqlite_database.h"
#include "gear_ref.h"
#include "material_uses.h"
#include "smithy_recipe.h"
#include "weapon_upgrade_recipe.h"

namespace user_data {
    class smithy_book {
    private:
        //// these fields cannot be changed
        std::map<gear_ref, std::vector<smithy_recipe>> recipes;
        std::map<int, std::vector<gear_ref>> gear_by_key; // item id -> gear
        std::map<int, std::optional<weapon_upgrade_recipe>> upgrades; // weapon id -> how others become it
        std::map<int, material_uses> uses; // by item id
        ////

    public:
        smithy_book() = default;

        [[nodiscard]] static smithy_book load(const common::sqlite_database& database);

        // empty for gear without a recipe
        [[nodiscard]] const std::vector<smithy_recipe>& recipes_of(const gear_ref& gear) const;

        // each gear once: pieces, weapons, decorations, by name within; empty for an item that is no key material
        [[nodiscard]] const std::vector<gear_ref>& key_for(int item_id) const;

        // nothing for a weapon no other one becomes
        [[nodiscard]] const std::optional<weapon_upgrade_recipe>& upgrade_to(int weapon_id) const;

        // zeros for an item the smithy does not take
        [[nodiscard]] material_uses uses_of(int item_id) const;
    };
} // user_data

#endif //MHFU_APP_SMITHY_BOOK_H
