#include "import_runner.h"

#include <exception>
#include <string>

#include <QtConcurrent/QtConcurrentRun>

#include "import/import_game.h"
#include "import/line_stream.h"
#include "notices/text_of.h"

import_runner::import_runner(QObject* parent) : QObject(parent) {
}

void import_runner::start(const std::filesystem::path& iso, const std::filesystem::path& database) {
    running = QtConcurrent::run([this, iso, database] {
        std::optional<notices::notice_text> error;
        try {
            importer::line_stream log([this](const std::string& line) {
                const QString text = QString::fromStdString(line);
                QMetaObject::invokeMethod(this, [this, text] { Q_EMIT progress(text); }, Qt::QueuedConnection);
            });
            importer::import_game(iso, database, log);
            log.flush();
        }
        catch (const std::exception& exception) {
            error = notices::text_of(exception, notices::notice_subject::iso);
        }
        QMetaObject::invokeMethod(this, [this, error] { Q_EMIT finished(error); }, Qt::QueuedConnection);
    });
}

import_runner::~import_runner() {
    running.waitForFinished();
}

bool import_runner::is_running() const {
    return running.isRunning();
}

void import_runner::wait() {
    running.waitForFinished();
}
