#include "statements.h"

#include <sstream>
#include <stdexcept>

#include "common/string_tools.h"

namespace {
    // the structure is part of the program, so it runs from any directory
    constexpr char schema_sql[] = {
#embed "../db/schema.sql"
    };
}

std::vector<std::string> output::drop_statements() {
    std::vector<std::string> out;
    const std::vector<std::string>& names = model::table_names();
    // the other way around than they are created, or the foreign keys would not let go
    for (auto name = names.rbegin(); name != names.rend(); ++name) {
        out.push_back("DROP TABLE IF EXISTS " + *name);
    }
    return out;
}

std::vector<std::string> output::create_statements() {
    const std::string content(schema_sql, sizeof schema_sql);
    std::vector<std::string> out;
    std::string statement;
    std::stringstream stream(content);
    std::string line;
    while (std::getline(stream, line)) {
        // comments are dropped so that a semicolon inside one cannot split a statement
        const size_t comment = line.find("--");
        if (comment != std::string::npos) {
            line = line.substr(0, comment);
        }
        size_t start = 0;
        size_t semicolon;
        while ((semicolon = line.find(';', start)) != std::string::npos) {
            statement += line.substr(start, semicolon - start);
            if (!util::string_tools::trim(statement).empty()) {
                out.push_back(util::string_tools::trim(statement));
            }
            statement.clear();
            start = semicolon + 1;
        }
        statement += line.substr(start);
        statement.push_back('\n');
    }
    if (!util::string_tools::trim(statement).empty()) {
        throw std::runtime_error("The built-in schema ends with a statement that has no semicolon");
    }
    if (out.empty()) {
        throw std::runtime_error("The built-in schema holds no statement");
    }
    return out;
}

std::vector<std::string> output::insert_statements(const model::database& built, const size_t rows_per_statement) {
    if (rows_per_statement == 0) {
        throw std::runtime_error("A statement has to hold at least one row");
    }
    std::vector<std::string> out;
    for (const model::table& table : built.tables) {
        std::string columns;
        for (const std::string& column : table.columns) {
            columns += columns.empty() ? "" : ", ";
            columns += column;
        }
        for (size_t first = 0; first < table.rows.size(); first += rows_per_statement) {
            const size_t last = std::min(first + rows_per_statement, table.rows.size());
            std::string statement = "INSERT INTO " + table.name + "(" + columns + ")\nVALUES ";
            for (size_t index = first; index < last; index++) {
                statement += index == first ? "" : ",\n       ";
                statement += "(";
                const std::vector<model::value>& row = table.rows.at(index);
                for (size_t position = 0; position < row.size(); position++) {
                    if (position != 0) {
                        statement += ", ";
                    }
                    statement += row.at(position).literal();
                }
                statement += ")";
            }
            out.push_back(statement);
        }
    }
    return out;
}
