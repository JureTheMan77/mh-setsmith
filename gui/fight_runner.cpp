#include "fight_runner.h"

#include <chrono>
#include <exception>
#include <memory>
#include <optional>
#include <utility>

#include "app_files.h"
#include "common/free_memory.h"
#include "common/idle_thread.h"
#include "common/sqlite_error.h"
#include "import/import_game.h"
#include "import/monster_fights.h"
#include "notices/text_of.h"

namespace {
    // the last ISO that was read
    struct read_iso {
        std::optional<iso_file> file;
        std::optional<importer::monster_fights> fights;
    };

    notices::notice_text text_of(const std::exception& failure) {
        return notices::text_of(failure, notices::notice_subject::iso);
    }
}

fight_runner::fight_runner(fight_source source, QObject* parent) : QObject(parent), source(std::move(source)) {
}

fight_runner::~fight_runner() {
    cancel();
}

fight_work fight_runner::from_iso() {
    return [read = std::make_shared<read_iso>()](const iso_file& iso, const std::string& monster, const std::filesystem::path& database, const importer::fight_watch& watch) {
        if (read->file != iso) {
            if (!iso.is_there()) {
                throw no_iso_error("The ISO is not there");
            }
            read->file.reset();
            try {
                read->fights.emplace(to_path(iso.get_path()));
            }
            catch (const std::exception& failure) {
                // it was there a moment ago
                throw no_iso_error(failure.what());
            }
            read->file = iso;
        }
        read->fights->simulate(monster, database, watch);
    };
}

void fight_runner::start(const iso_file& iso, const std::string& monster, const std::filesystem::path& database) {
    running = true;
    if (!work) {
        work = source();
    }
    // the last one ended, so this waits for nothing
    thread = std::jthread([this, iso, monster, database, mine = ++number](const std::stop_token& stop) {
        common::make_this_thread_idle();
        const auto begun = std::chrono::steady_clock::now();
        fight_end end = fight_end::done;
        std::shared_ptr<const user_data::monster_list> monsters;
        notices::notice_text problem("", "");
        try {
            work(iso, monster, database,
                 {.progress = [this, mine](const int done, const int all) {
                     QMetaObject::invokeMethod(this, [this, mine, done, all] {
                         if (mine == number) {
                             Q_EMIT progress(done, all);
                         }
                     }, Qt::QueuedConnection);
                 },
                  .stop = stop, .thread_started = common::make_this_thread_idle});
            monsters = std::make_shared<const user_data::monster_list>(user_data::monster_list::load(database));
        }
        catch (const importer::import_stopped&) {
            end = fight_end::stopped;
        }
        catch (const no_iso_error&) {
            end = fight_end::no_iso;
        }
        catch (const common::sqlite_error& failure) {
            end = failure.is_locked() ? fight_end::locked : fight_end::cannot_go_on;
            problem = text_of(failure);
        }
        catch (const std::exception& failure) {
            end = fight_end::failed;
            problem = text_of(failure);
        }
        const fight_outcome outcome(monster, end, std::move(monsters), std::move(problem), std::chrono::steady_clock::now() - begun);
        QMetaObject::invokeMethod(this, [this, mine, outcome] {
            if (mine == number) {
                running = false;
                Q_EMIT finished(outcome);
            }
        }, Qt::QueuedConnection);
    });
}

void fight_runner::forget() {
    if (work) {
        work = nullptr;
        common::return_free_memory();
    }
}

void fight_runner::stop() {
    thread.request_stop();
}

void fight_runner::cancel() {
    stop();
    if (thread.joinable()) {
        thread.join();
    }
    number++;
    running = false;
}
