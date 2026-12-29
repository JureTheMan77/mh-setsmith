//
// An import for the window tests: it tells and stops as the importer does and writes the game data ctest has built, without the fights of the monsters, which take minutes.
//

#ifndef SETSMITH_QUICK_IMPORT_H
#define SETSMITH_QUICK_IMPORT_H

#include <chrono>
#include <filesystem>
#include <ostream>
#include <stop_token>
#include <thread>

#include <QString>

#include "app_files.h"
#include "import/import_game.h"
#include "import_runner.h"

namespace gui_test {
    using namespace std::chrono_literals;

    // the writing is always finished, as that of the importer
    inline import_work quick_import(const std::chrono::milliseconds watching = 50ms, const std::chrono::milliseconds writing = 0ms) {
        return [=](const std::filesystem::path& iso, const std::filesystem::path& database, std::ostream& log, const std::stop_token& stop) {
            log << "reading " << to_qstring(iso).toStdString() << "\n";
            const auto all = watching / 10ms;
            for (int done = 1; done <= all; done++) {
                std::this_thread::sleep_for(10ms);
                if (stop.stop_requested()) {
                    throw importer::import_stopped();
                }
                log << "watching the monsters fight, " << done << " of " << all << "\n";
            }
            std::filesystem::create_directories(database.parent_path());
            std::filesystem::path building = database;
            building += ".new";
            std::filesystem::copy_file(to_path(qEnvironmentVariable("SETSMITH_DB")), building, std::filesystem::copy_options::overwrite_existing);
            std::this_thread::sleep_for(writing);
            std::filesystem::rename(building, database);
        };
    }
}

#endif //SETSMITH_QUICK_IMPORT_H
