//
// Runs an import on a worker thread and reports back on the thread of the window.
//

#ifndef SETSMITH_IMPORT_RUNNER_H
#define SETSMITH_IMPORT_RUNNER_H
#include <filesystem>

#include <QFuture>
#include <QObject>
#include <QString>
#include <optional>
#include <stop_token>

#include "notices/notice_text.h"

class import_runner : public QObject {
    Q_OBJECT

private:
    QFuture<void> running;
    // a new one for every import
    std::stop_source stopper;

public:
    explicit import_runner(QObject* parent = nullptr);
    // the worker reports to this object, so it stops the import and waits for it before it goes
    ~import_runner() override;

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
