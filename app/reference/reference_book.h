//
// What only the reference needs of the game data: the quests and where the items come from.
//

#ifndef MHFU_APP_REFERENCE_BOOK_H
#define MHFU_APP_REFERENCE_BOOK_H

#include <filesystem>
#include <map>
#include <vector>

#include "common/sqlite_database.h"
#include "item_facts.h"
#include "material_source.h"
#include "quest_page.h"

namespace user_data {
    class reference_book {
    private:
        std::map<int, quest_page> quests;
        std::map<int, item_facts> facts;
        std::map<int, std::vector<material_source>> sources; // by item id

        reference_book() = default;

        void load_items(const common::sqlite_database& database);
        void load_quests(const common::sqlite_database& database);
        void add_quest_sources();

    public:
        // reads the file only, throws when it is of another version or cannot be read
        [[nodiscard]] static reference_book load(const std::filesystem::path& file);

        // by number
        [[nodiscard]] const std::map<int, quest_page>& get_quests() const {
            return quests;
        }

        // out_of_range for an unknown one
        [[nodiscard]] const quest_page& quest(int id) const;
        [[nodiscard]] const item_facts& facts_of(int item_id) const;

        // by way, then by rank and name; empty for an item nothing gives
        [[nodiscard]] const std::vector<material_source>& sources_of(int item_id) const;
    };
} // user_data

#endif //MHFU_APP_REFERENCE_BOOK_H
