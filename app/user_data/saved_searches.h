//
// The searches the player saved, each with its sets.
//

#ifndef MHFU_APP_SAVED_SEARCHES_H
#define MHFU_APP_SAVED_SEARCHES_H

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "common/sqlite_database.h"
#include "saved_search.h"
#include "saved_set.h"
#include "search_conditions.h"
#include "search_summary.h"

namespace user_data {
    class saved_searches {
    private:
        //// these fields cannot be changed
        common::sqlite_database database;
        ////

        explicit saved_searches(common::sqlite_database database);

        [[nodiscard]] search_conditions read_conditions(int id) const;
        [[nodiscard]] std::vector<std::string> read_names(int id, const std::string& kind) const;
        [[nodiscard]] std::vector<saved_set> read_sets(int id) const;

    public:
        // see user_file::open
        [[nodiscard]] static saved_searches open(const std::filesystem::path& file);

        // everything in one transaction, returns the id of the saved search
        int save(const std::string& saved_at, const std::string& name, const search_conditions& conditions, const std::vector<saved_set>& sets);

        // newest first, at the same time the later saved first
        [[nodiscard]] std::vector<search_summary> list() const;

        [[nodiscard]] std::optional<saved_search> load(int id) const;

        void rename(int id, const std::string& name);

        void remove(int id);
    };
} // user_data

#endif //MHFU_APP_SAVED_SEARCHES_H
