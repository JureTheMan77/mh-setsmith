#include "inspect.h"

#include <stdexcept>
#include <string>

#include "common/schema_version.h"
#include "common/sqlite_database.h"
#include "common/sqlite_statement.h"
#include "notices/problem_of.h"

namespace {
    int single_number(const common::sqlite_database& database, const std::string& sql) {
        common::sqlite_statement query = database.prepare(sql);
        return query.step() ? query.column_int(0) : 0;
    }
}

game_data_status::game_data_summary game_data_status::inspect(const std::filesystem::path& file) {
    std::error_code ignored;
    if (!std::filesystem::exists(file, ignored)) {
        return {game_data_state::missing, std::nullopt, 0, 0, 0, 0, 0};
    }
    try {
        const common::sqlite_database database = common::sqlite_database::open_read_only(file);
        const int version = single_number(database, "PRAGMA user_version");
        // setsmith-import never writes version 0, such a file is empty or cut short
        if (version == 0) {
            throw std::runtime_error("the file holds no game data");
        }
        if (version != common::SCHEMA_VERSION) {
            return {game_data_state::other_schema, std::nullopt, version, 0, 0, 0, 0};
        }
        return {
            game_data_state::ready, std::nullopt, version, single_number(database, "SELECT COUNT(*) FROM ARMOR_PIECES"), single_number(database, "SELECT COUNT(*) FROM DECORATIONS"),
            single_number(database, "SELECT COUNT(*) FROM WEAPON"), single_number(database, "SELECT COUNT(*) FROM SKILLS")
        };
    }
    catch (const std::exception& error) {
        return {game_data_state::unreadable, notices::problem_of(error, notices::notice_subject::game_data), 0, 0, 0, 0, 0};
    }
}
