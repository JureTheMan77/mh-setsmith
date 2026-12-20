#include "importer.h"

#include <ostream>

#include "common/string_tools.h"
#include "iso/iso_image.h"
#include "model/model.h"
#include "sql/database.h"
#include "sql/statements.h"

namespace {
    // how many rows one INSERT carries, the same batches as before so that --sql stays comparable
    constexpr size_t rows_per_statement = 500;
}

game::data importer::read_game(const std::filesystem::path& iso, std::ostream& log) {
    log << "reading " << util::string_tools::path_text(iso) << "\n";
    const iso::iso_image image(iso);
    return game::read(image);
}

importer::statements importer::build_statements(const game::data& from_game) {
    const model::database built = model::build(from_game);
    std::vector<std::string> rows = output::insert_statements(built, rows_per_statement);
    std::vector<std::string> structure = output::drop_statements();
    const std::vector<std::string> creates = output::create_statements();
    structure.insert(structure.end(), creates.begin(), creates.end());
    return {std::move(structure), std::move(rows), built.notes};
}

void importer::import_game(const std::filesystem::path& iso, const std::filesystem::path& database, std::ostream& log) {
    const statements built = build_statements(read_game(iso, log));
    log << "writing to " << util::string_tools::path_text(database) << "\n";
    output::run(database, built.get_structure(), built.get_rows(), log);
    for (const std::string& line : built.get_notes()) {
        log << line << "\n";
    }
}
