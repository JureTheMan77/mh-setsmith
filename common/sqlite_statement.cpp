#include "sqlite_statement.h"
#include "sqlite_error.h"

#include <format>
#include <stdexcept>
#include <sqlite3.h>

namespace common {
    void sqlite_statement::finalizer::operator()(sqlite3_stmt* statement) const {
        sqlite3_finalize(statement);
    }

    sqlite_statement::sqlite_statement(sqlite3_stmt* prepared) : statement(prepared) {
    }

    void sqlite_statement::fail(const int code, const std::string& what) const {
        const char* sql = sqlite3_sql(statement.get());
        throw sqlite_error(sqlite3_extended_errcode(sqlite3_db_handle(statement.get())), what + ": " + sqlite3_errmsg(sqlite3_db_handle(statement.get())) + " (" + sqlite3_errstr(code) + ") in: " + (sql != nullptr ? sql : ""));
    }

    void sqlite_statement::bind(const int position, const int value) {
        const int code = sqlite3_bind_int(statement.get(), position, value);
        if (code != SQLITE_OK) {
            fail(code, std::format("Cannot bind parameter {}", position));
        }
    }

    void sqlite_statement::bind(const int position, const std::string_view value) {
        const int code = sqlite3_bind_text(statement.get(), position, value.data(), static_cast<int>(value.size()), SQLITE_TRANSIENT);
        if (code != SQLITE_OK) {
            fail(code, std::format("Cannot bind parameter {}", position));
        }
    }

    void sqlite_statement::bind_null(const int position) {
        const int code = sqlite3_bind_null(statement.get(), position);
        if (code != SQLITE_OK) {
            fail(code, std::format("Cannot bind parameter {}", position));
        }
    }

    bool sqlite_statement::step() {
        const int code = sqlite3_step(statement.get());
        if (code == SQLITE_ROW) {
            return true;
        }
        if (code == SQLITE_DONE) {
            return false;
        }
        fail(code, "Query failed");
    }

    int sqlite_statement::column_int(const int column) const {
        return sqlite3_column_int(statement.get(), column);
    }

    double sqlite_statement::column_double(const int column) const {
        return sqlite3_column_double(statement.get(), column);
    }

    std::string sqlite_statement::column_text(const int column) const {
        const unsigned char* text = sqlite3_column_text(statement.get(), column);
        return text != nullptr ? std::string(reinterpret_cast<const char*>(text), static_cast<size_t>(sqlite3_column_bytes(statement.get(), column))) : std::string();
    }

    std::string sqlite_statement::column_blob(const int column) const {
        const void* bytes = sqlite3_column_blob(statement.get(), column);
        return bytes != nullptr ? std::string(static_cast<const char*>(bytes), static_cast<size_t>(sqlite3_column_bytes(statement.get(), column))) : std::string();
    }

    bool sqlite_statement::column_is_null(const int column) const {
        return sqlite3_column_type(statement.get(), column) == SQLITE_NULL;
    }
} // common
