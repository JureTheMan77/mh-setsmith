#include "user_file.h"

#include <array>
#include <string>

#include "newer_file_error.h"
#include "store_rows.h"

using namespace user_data::store_rows;

namespace {
    // the structure of version 1 and the steps after it, part of the program like the queries of the searcher
    constexpr char user_schema_sql[] = {
#embed "../user_schema.sql"
    };
    constexpr char user_schema_2_sql[] = {
#embed "../user_schema_2.sql"
    };
    constexpr char user_schema_3_sql[] = {
#embed "../user_schema_3.sql"
    };
    constexpr char user_schema_4_sql[] = {
#embed "../user_schema_4.sql"
    };
    constexpr char user_schema_5_sql[] = {
#embed "../user_schema_5.sql"
    };
    constexpr char user_schema_6_sql[] = {
#embed "../user_schema_6.sql"
    };
    constexpr char user_schema_7_sql[] = {
#embed "../user_schema_7.sql"
    };
    constexpr char user_schema_8_sql[] = {
#embed "../user_schema_8.sql"
    };
    constexpr char user_schema_9_sql[] = {
#embed "../user_schema_9.sql"
    };
    constexpr char user_schema_10_sql[] = {
#embed "../user_schema_10.sql"
    };
    constexpr char user_schema_11_sql[] = {
#embed "../user_schema_11.sql"
    };
    constexpr char user_schema_12_sql[] = {
#embed "../user_schema_12.sql"
    };
    constexpr char user_schema_13_sql[] = {
#embed "../user_schema_13.sql"
    };
    constexpr char user_schema_14_sql[] = {
#embed "../user_schema_14.sql"
    };

    // step N brings a file of version N to version N + 1
    const std::array<std::string, user_data::user_file::VERSION> upgrade_steps = {
        std::string(user_schema_sql, sizeof user_schema_sql),
        std::string(user_schema_2_sql, sizeof user_schema_2_sql),
        std::string(user_schema_3_sql, sizeof user_schema_3_sql),
        std::string(user_schema_4_sql, sizeof user_schema_4_sql),
        std::string(user_schema_5_sql, sizeof user_schema_5_sql),
        std::string(user_schema_6_sql, sizeof user_schema_6_sql),
        std::string(user_schema_7_sql, sizeof user_schema_7_sql),
        std::string(user_schema_8_sql, sizeof user_schema_8_sql),
        std::string(user_schema_9_sql, sizeof user_schema_9_sql),
        std::string(user_schema_10_sql, sizeof user_schema_10_sql),
        std::string(user_schema_11_sql, sizeof user_schema_11_sql),
        std::string(user_schema_12_sql, sizeof user_schema_12_sql),
        std::string(user_schema_13_sql, sizeof user_schema_13_sql),
        std::string(user_schema_14_sql, sizeof user_schema_14_sql),
    };

    int version_of(const common::sqlite_database& database) {
        common::sqlite_statement query = database.prepare("PRAGMA user_version");
        return query.step() ? query.column_int(0) : 0;
    }
}

common::sqlite_database user_data::user_file::open(const std::filesystem::path& file) {
    common::sqlite_database database = common::sqlite_database::open_or_create(file);
    const int version = version_of(database);
    if (version > VERSION) {
        throw newer_file_error(version, VERSION);
    }
    if (version < VERSION) {
        in_transaction(database, [&] {
            for (int step = version; step < VERSION; step++) {
                database.execute(upgrade_steps.at(step));
            }
        });
    }
    return database;
}
