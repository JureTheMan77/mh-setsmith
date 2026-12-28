//
// The monster the damage of a weapon is for, kept between runs.
//

#ifndef MHFU_APP_CHOSEN_MONSTER_H
#define MHFU_APP_CHOSEN_MONSTER_H

#include <filesystem>

#include "common/sqlite_database.h"
#include "hunted_monster.h"

namespace user_data {
    class chosen_monster {
    private:
        //// these fields cannot be changed
        common::sqlite_database database;
        ////

        explicit chosen_monster(common::sqlite_database database);

    public:
        // see user_file::open
        [[nodiscard]] static chosen_monster open(const std::filesystem::path& file);

        void save(const hunted_monster& monster);

        // the game data may no longer have it, without a choice no monster in G rank
        [[nodiscard]] hunted_monster load() const;
    };
} // user_data

#endif //MHFU_APP_CHOSEN_MONSTER_H
