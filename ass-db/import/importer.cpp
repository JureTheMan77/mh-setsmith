#include "importer.h"

#include <ostream>
#include <utility>

#include "common/string_tools.h"
#include "iso/iso_image.h"
#include "model/model.h"
#include "sql/database.h"
#include "sql/statements.h"

namespace {
    // how many rows one INSERT carries, the same batches as before so that --sql stays comparable
    constexpr size_t rows_per_statement = 500;

    std::function<void(int, int)> tell_tenths(std::ostream& log, std::string what) {
        return [&log, what = std::move(what), told = 0](const int done, const int all) mutable {
            if (const int tenth = 10 * done / all; tenth > told) {
                told = tenth;
                log << what << ", " << done << " of " << all << "\n";
            }
        };
    }
}

std::function<void(int, int)> importer::tell_fights(std::ostream& log) {
    return tell_tenths(log, "watching the monsters fight");
}

game::data importer::read_game(const std::filesystem::path& iso, std::ostream& log, std::stop_token stop, const fights which) {
    log << "reading " << util::string_tools::path_text(iso) << "\n";
    const iso::iso_image image(iso);
    try {
        game::data out = which == fights::later ? game::read_tables(image) : game::read(image, {.progress = tell_fights(log), .stop = stop});
        game::read_routes(image, out, {.progress = tell_tenths(log, "following the monsters"), .stop = std::move(stop)});
        return out;
    }
    catch (const game::reading_stopped&) {
        throw import_stopped();
    }
}

importer::statements importer::build_statements(const game::data& from_game) {
    const model::database built = model::build(from_game);
    std::vector<std::string> rows = output::insert_statements(built, rows_per_statement);
    std::vector<std::string> structure = output::drop_statements();
    const std::vector<std::string> creates = output::create_statements();
    structure.insert(structure.end(), creates.begin(), creates.end());
    return {std::move(structure), std::move(rows), built.notes};
}

void importer::import_game(const std::filesystem::path& iso, const std::filesystem::path& database, std::ostream& log, std::stop_token stop, const fights which) {
    const statements built = build_statements(read_game(iso, log, stop, which));
    // the last chance, the writing is always finished
    if (stop.stop_requested()) {
        throw import_stopped();
    }
    log << "writing to " << util::string_tools::path_text(database) << "\n";
    output::run(database, built.get_structure(), built.get_rows(), log);
    for (const std::string& line : built.get_notes()) {
        log << line << "\n";
    }
}
