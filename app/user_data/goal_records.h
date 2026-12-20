//
// The sets the player keeps as goals, with the weapon and the ways they chose.
//

#ifndef MHFU_APP_GOAL_RECORDS_H
#define MHFU_APP_GOAL_RECORDS_H

#include <filesystem>
#include <string>
#include <vector>

#include "common/sqlite_database.h"
#include "data_structures/bowgun_state.h"
#include "goal_content.h"
#include "goal_set.h"
#include "named_row_way.h"

namespace user_data {
    class goal_records {
    private:
        //// these fields cannot be changed
        common::sqlite_database database;
        ////

        explicit goal_records(common::sqlite_database database);

    public:
        // see user_file::open
        [[nodiscard]] static goal_records open(const std::filesystem::path& file);

        // everything in one transaction, returns the id of the goal
        int add_goal(const std::string& saved_at, const std::string& name, const goal_content& content);

        // newest first, at the same time the later saved first
        [[nodiscard]] std::vector<goal_set> load_goals() const;

        void rename_goal(int id, const std::string& name);

        // empty for no weapon; the ways of the weapon before stay
        void set_goal_weapon(int id, const std::string& weapon_name);

        // replaces the way of this row only
        void set_goal_way(int id, const named_row_way& way);

        void set_goal_bowgun_target(int id, const std::string& weapon_name, const data_structures::bowgun_state& target);

        void remove_goal(int id);
    };
} // user_data

#endif //MHFU_APP_GOAL_RECORDS_H
