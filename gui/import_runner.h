//
// Runs an import on a worker thread and reports back on the thread of the window.
//

#ifndef SETSMITH_IMPORT_RUNNER_H
#define SETSMITH_IMPORT_RUNNER_H
#include <filesystem>
#include <functional>
#include <iosfwd>

#include <QFuture>
#include <QObject>
#include <QString>
#include <optional>
#include <stop_token>

#include "notices/notice_text.h"

// the whole import: reads the ISO, writes the database and what it does to the log, throws importer::import_stopped when it is asked to stop
using import_work = std::function<void(const std::filesystem::path& iso, const std::filesystem::path& database, std::ostream& log, const std::stop_token& stop)>;

class import_runner : public QObject {
    Q_OBJECT

private:
    import_work work;
    QFuture<void> running;
    // a new one for every import
    std::stop_source stopper;

public:
    explicit import_runner(import_work work = from_iso(), QObject* parent = nullptr);
    // the worker reports to this object, so it stops the import and waits for it before it goes
    ~import_runner() override;

    // what the program does
    [[nodiscard]] static import_work from_iso();

    void start(const std::filesystem::path& iso, const std::filesystem::path& database);

    // returns at once, an import that is writing already finishes
    void stop();

    [[nodiscard]] bool is_running() const;

    void wait();

Q_SIGNALS:
    // one line of what the importer writes
    void progress(const QString& line);
    // empty when the import succeeded
    void finished(const std::optional<notices::notice_text>& error);
    // instead of finished, the game data is as before
    void stopped();
};

#endif //SETSMITH_IMPORT_RUNNER_H
