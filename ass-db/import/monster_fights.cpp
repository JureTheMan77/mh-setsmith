#include "monster_fights.h"

#include <algorithm>
#include <iterator>
#include <stdexcept>
#include <utility>

#include "common/sqlite_database.h"
#include "common/string_tools.h"
#include "game/fight_sources.h"
#include "import/import_game.h"
#include "iso/iso_image.h"
#include "model/model.h"
#include "sql/statements.h"

namespace {
    constexpr std::size_t rows_per_statement = 500;

    std::unique_ptr<const game::fight_sources> read_sources(const std::filesystem::path& iso) {
        const iso::iso_image image(iso);
        return std::make_unique<const game::fight_sources>(image, game::read_tables(image));
    }

    bool is_done(const common::sqlite_database& database, const int kind) {
        common::sqlite_statement found = database.prepare("SELECT 1 FROM MONSTER_FIGHT WHERE MONSTER_ID = ?");
        found.bind(1, kind);
        return found.step();
    }

    // runs the work with the file locked for writing, a failure leaves it as it was
    template<typename work>
    void in_transaction(const std::filesystem::path& file, const work& run) {
        common::sqlite_database database = common::sqlite_database::open_for_writing(file);
        database.execute("BEGIN IMMEDIATE");
        run(database);
        database.execute("COMMIT");
    }
}

importer::monster_fights::monster_fights(const std::filesystem::path& iso) : sources(read_sources(iso)) {
}

importer::monster_fights::monster_fights(monster_fights&&) noexcept = default;
importer::monster_fights& importer::monster_fights::operator=(monster_fights&&) noexcept = default;
importer::monster_fights::~monster_fights() = default;

void importer::monster_fights::simulate(const std::string& monster, const std::filesystem::path& database, const fight_watch& watch) const {
    const std::vector<game::monster>& all = sources->get_monsters();
    const auto found = std::ranges::find(all, monster, [](const game::monster& one) { return util::string_tools::trim(one.name); });
    if (found == all.end()) {
        throw std::invalid_argument("The game has no monster called " + monster);
    }
    bool done = false;
    in_transaction(database, [&](common::sqlite_database& open) {
        done = is_done(open, found->kind);
        // only a change tells a file that cannot be written, better now than after the fights
        common::sqlite_statement version = open.prepare("PRAGMA user_version");
        open.execute("PRAGMA user_version = " + std::to_string(version.step() ? version.column_int(0) : 0));
    });
    if (done) {
        return;
    }
    model::database built;
    try {
        const game::simulated_monsters simulated = sources->simulate_one(static_cast<std::size_t>(found - all.begin()),
                                                                         {.progress = watch.progress, .stop = watch.stop, .threads = watch.threads, .thread_started = watch.thread_started});
        built.tables = model::fight_tables(simulated.monsters);
        std::ranges::move(model::walk_tables(simulated.routes), std::back_inserter(built.tables));
    }
    catch (const game::reading_stopped&) {
        throw import_stopped();
    }
    const std::vector<std::string> rows = output::insert_statements(built, rows_per_statement);
    in_transaction(database, [&](common::sqlite_database& open) {
        // another program may have been faster
        if (!is_done(open, found->kind)) {
            std::ranges::for_each(rows, [&](const std::string& one) { open.execute(one); });
        }
    });
}
