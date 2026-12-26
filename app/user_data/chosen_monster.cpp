#include "chosen_monster.h"

#include <utility>

#include "store_rows.h"
#include "user_file.h"

using namespace user_data::store_rows;

user_data::chosen_monster::chosen_monster(common::sqlite_database database) : database(std::move(database)) {
}

user_data::chosen_monster user_data::chosen_monster::open(const std::filesystem::path& file) {
    return chosen_monster(user_file::open(file));
}

void user_data::chosen_monster::save(const std::optional<std::string>& name) {
    in_transaction(database, [&] {
        database.execute("DELETE FROM CHOSEN_MONSTER");
        if (name) {
            common::sqlite_statement insert = database.prepare("INSERT INTO CHOSEN_MONSTER (ID, NAME) VALUES (1, ?)");
            insert.bind(1, *name);
            run(std::move(insert));
        }
    });
}

std::optional<std::string> user_data::chosen_monster::load() const {
    common::sqlite_statement query = database.prepare("SELECT NAME FROM CHOSEN_MONSTER WHERE ID = 1");
    return query.step() ? std::optional(query.column_text(0)) : std::nullopt;
}
