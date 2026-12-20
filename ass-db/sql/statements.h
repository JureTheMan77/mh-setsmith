//
// Turning the model into statements. The same statements go to standard output and to the database,
// so what the program prints is exactly what it would have run.
//

#ifndef MHFU_ASS_DB_STATEMENTS_H
#define MHFU_ASS_DB_STATEMENTS_H

#include <string>
#include <vector>

#include "../model/model.h"

namespace output {
    // DROP TABLE for every table of the model, children before parents
    std::vector<std::string> drop_statements();

    // the statements of db/schema.sql, built into the program, which is the source of truth for the structure
    std::vector<std::string> create_statements();

    // one INSERT per batch of rows, in the order the tables have to be filled
    std::vector<std::string> insert_statements(const model::database& built, size_t rows_per_statement);
}

#endif //MHFU_ASS_DB_STATEMENTS_H
