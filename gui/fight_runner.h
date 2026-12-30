//
// Watches the fights of one monster on threads of the lowest priority and reports back on the thread of the window.
//

#ifndef SETSMITH_FIGHT_RUNNER_H
#define SETSMITH_FIGHT_RUNNER_H

#include <filesystem>
#include <functional>
#include <stdexcept>
#include <string>
#include <thread>

#include <QObject>

#include "fight_outcome.h"
#include "iso_file.h"

namespace importer {
    struct fight_watch;
}

// the ISO is not there, or it is another one
class no_iso_error : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

// Writes the fights of the monster into the database. Throws importer::import_stopped when it is asked to stop and no_iso_error without the ISO.
using fight_work = std::function<void(const iso_file& iso, const std::string& monster, const std::filesystem::path& database, const importer::fight_watch& watch)>;
// what the work keeps between the monsters goes with it
using fight_source = std::function<fight_work()>;

class fight_runner : public QObject {
    Q_OBJECT

private:
    fight_source source;
    fight_work work; // from the first start until forget
    bool running = false;
    int number = 0; // of the last start, what a cancelled one still tells is thrown away
    std::jthread thread;

public:
    explicit fight_runner(fight_source source = from_iso, QObject* parent = nullptr);
    ~fight_runner() override;

    // what the program does, it reads the ISO once and keeps what the fights need of it, some 100 MB
    [[nodiscard]] static fight_work from_iso();

    // one at a time, the next one after finished
    void start(const iso_file& iso, const std::string& monster, const std::filesystem::path& database);

    // returns at once, finished comes later
    void stop();

    // Stops and waits, the database is closed when this returns; nothing more is told. On a busy computer it may take seconds.
    void cancel();

    // when no other monster comes soon, not while it is running
    void forget() {
        work = nullptr;
    }

    // until finished
    [[nodiscard]] bool is_running() const {
        return running;
    }

Q_SIGNALS:
    void progress(int done, int all);
    void finished(const fight_outcome& outcome);
};

#endif //SETSMITH_FIGHT_RUNNER_H
