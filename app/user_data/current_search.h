//
// The search the form holds, kept between runs.
//

#ifndef MHFU_APP_CURRENT_SEARCH_H
#define MHFU_APP_CURRENT_SEARCH_H

#include <filesystem>
#include <optional>

#include "common/sqlite_database.h"
#include "search_conditions.h"

namespace user_data {
    class current_search {
    private:
        //// these fields cannot be changed
        common::sqlite_database database;
        ////

        explicit current_search(common::sqlite_database database);

    public:
        // see user_file::open
        [[nodiscard]] static current_search open(const std::filesystem::path& file);

        // the search the form holds, replaced in one transaction
        void save_current(const search_conditions& conditions);

        // nothing until a current search was saved
        [[nodiscard]] std::optional<search_conditions> load_current() const;
    };
} // user_data

#endif //MHFU_APP_CURRENT_SEARCH_H
