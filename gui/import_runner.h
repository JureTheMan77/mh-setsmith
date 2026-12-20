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

#include "notices/notice_text.h"

class import_runner : public QObject {
    Q_OBJECT

private:
    QFuture<void> running;

public:
    explicit import_runner(QObject* parent = nullptr);
    // the worker reports to this object, so it waits for the import before it goes
    ~import_runner() override;

    void start(const std::filesystem::path& iso, const std::filesystem::path& database);

    [[nodiscard]] bool is_running() const;

    // the import cannot be stopped, this only waits for its end
    void wait();

Q_SIGNALS:
    // one line of what the importer writes
    void progress(const QString& line);
    // empty when the import succeeded
    void finished(const std::optional<notices::notice_text>& error);
};

#endif //SETSMITH_IMPORT_RUNNER_H
