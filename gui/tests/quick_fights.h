//
// Fights for the window tests: they tell and stop as the real ones do and take the rows from the game data ctest has built, which would take minutes.
//

#ifndef SETSMITH_QUICK_FIGHTS_H
#define SETSMITH_QUICK_FIGHTS_H

#include <atomic>
#include <chrono>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <thread>

#include "app_files.h"
#include "fight_runner.h"
#include "import/import_game.h"
#include "import/monster_fights.h"
#include "support/later_fights.h"

namespace gui_test {
    using namespace std::chrono_literals;

    constexpr int quick_fight_pieces = 5;

    // called before each piece, may throw or wait
    using fight_step = std::function<void(const std::string& monster, int piece)>;

    inline fight_source quick_fights(const std::chrono::milliseconds piece = 1ms, const fight_step& step = {}) {
        return [=] {
            return [=](const iso_file&, const std::string& monster, const std::filesystem::path& database, const importer::fight_watch& watch) {
                for (int done = 1; done <= quick_fight_pieces; done++) {
                    if (step) {
                        step(monster, done);
                    }
                    std::this_thread::sleep_for(piece);
                    if (watch.stop.stop_requested()) {
                        throw importer::import_stopped();
                    }
                    watch.progress(done, quick_fight_pieces);
                }
                test_support::finish_fights_of(monster, to_path(qEnvironmentVariable("SETSMITH_DB")), database);
            };
        };
    }

    // the monsters on the gate stand still in their first piece until they are let go
    class fight_gate {
    private:
        std::shared_ptr<std::atomic<bool>> open = std::make_shared<std::atomic<bool>>(false);

    public:
        void let_go() const {
            *open = true;
        }

        void close() const {
            *open = false;
        }

        // told the way as a long fight: it goes on in small steps, so it can be stopped
        [[nodiscard]] fight_source fights() const {
            return [open = open] {
                return [open](const iso_file&, const std::string& monster, const std::filesystem::path& database, const importer::fight_watch& watch) {
                    watch.progress(1, quick_fight_pieces);
                    while (!*open && !watch.stop.stop_requested()) {
                        std::this_thread::sleep_for(1ms);
                    }
                    // also when it was let go right after the stop
                    if (watch.stop.stop_requested()) {
                        throw importer::import_stopped();
                    }
                    test_support::finish_fights_of(monster, to_path(qEnvironmentVariable("SETSMITH_DB")), database);
                };
            };
        }
    };
}

#endif //SETSMITH_QUICK_FIGHTS_H
