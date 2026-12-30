//
// The large monsters of the game. Their fights may still be missing, the program watches them after the import.
//

#ifndef MHFU_APP_MONSTER_LIST_H
#define MHFU_APP_MONSTER_LIST_H

#include <filesystem>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "common/sqlite_database.h"
#include "target.h"
#include "user_data/hunted_monster.h"

namespace user_data {
    class monster_list {
    private:
        //// these fields cannot be changed
        std::vector<target> monsters; // by name
        target no_monster = target::none();
        ////

    public:
        explicit monster_list(std::vector<target> monsters = {}) : monsters(std::move(monsters)) {
        }

        [[nodiscard]] static monster_list load(const std::filesystem::path& file);
        // in a transaction of the caller, as read_monsters
        [[nodiscard]] static monster_list read(const common::sqlite_database& database);

        [[nodiscard]] const std::vector<target>& get() const {
            return monsters;
        }

        // target::none() without a name and for one the game does not have
        [[nodiscard]] const target& named(const std::optional<std::string>& name) const;

        // in its rank and with or without its attacks
        [[nodiscard]] target target_of(const hunted_monster& one) const;

        // the names of the ones whose fights are missing
        [[nodiscard]] std::vector<std::string> not_simulated() const;
    };
} // user_data

#endif //MHFU_APP_MONSTER_LIST_H
