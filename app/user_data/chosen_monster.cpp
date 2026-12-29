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

void user_data::chosen_monster::save(const hunted_monster& monster) {
    in_transaction(database, [&] {
        database.execute("DELETE FROM CHOSEN_MONSTER");
        common::sqlite_statement insert = database.prepare("INSERT INTO CHOSEN_MONSTER (ID, NAME, RANK, CLOSE_COATING, ATTACKS) VALUES (1, ?, ?, ?, ?)");
        if (monster.get_name()) {
            insert.bind(1, *monster.get_name());
        }
        insert.bind(2, std::to_underlying(monster.get_rank()));
        insert.bind(3, monster.uses_close_coating() ? 1 : 0);
        insert.bind(4, monster.has_attacks() ? 1 : 0);
        run(std::move(insert));
    });
}

user_data::hunted_monster user_data::chosen_monster::load() const {
    common::sqlite_statement query = database.prepare("SELECT NAME, RANK, NAME IS NULL, CLOSE_COATING, ATTACKS FROM CHOSEN_MONSTER WHERE ID = 1");
    if (!query.step()) {
        return {};
    }
    return {query.column_int(2) != 0 ? std::nullopt : std::optional(query.column_text(0)), static_cast<hunt_rank>(query.column_int(1)), query.column_int(3) != 0, query.column_int(4) != 0};
}
