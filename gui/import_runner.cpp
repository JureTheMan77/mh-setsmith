#include "import_runner.h"

#include <exception>
#include <string>
#include <utility>

#include <QtConcurrent/QtConcurrentRun>

#include "common/free_memory.h"
#include "import/import_game.h"
#include "import/line_stream.h"
#include "notices/text_of.h"

import_runner::import_runner(import_work work, QObject* parent) : QObject(parent), work(std::move(work)) {
}

import_work import_runner::from_iso() {
    return [](const std::filesystem::path& iso, const std::filesystem::path& database, std::ostream& log, const std::stop_token& stop) {
        // fight_control watches the fights after it
        importer::import_game(iso, database, log, stop, importer::fights::later);
    };
}

void import_runner::start(const std::filesystem::path& iso, const std::filesystem::path& database) {
    stopper = std::stop_source();
    running = QtConcurrent::run([this, iso, database, stop = stopper.get_token()] {
        std::optional<notices::notice_text> error;
        try {
            importer::line_stream log([this](const std::string& line) {
                const QString text = QString::fromStdString(line);
                QMetaObject::invokeMethod(this, [this, text] { Q_EMIT progress(text); }, Qt::QueuedConnection);
            });
            work(iso, database, log, stop);
            log.flush();
        }
        catch (const importer::import_stopped&) {
            QMetaObject::invokeMethod(this, [this] { Q_EMIT stopped(); }, Qt::QueuedConnection);
            return;
        }
        catch (const std::exception& exception) {
            error = notices::text_of(exception, notices::notice_subject::iso);
        }
        common::return_free_memory();
        QMetaObject::invokeMethod(this, [this, error] { Q_EMIT finished(error); }, Qt::QueuedConnection);
    });
}

import_runner::~import_runner() {
    stop();
    wait();
}

void import_runner::stop() {
    stopper.request_stop();
}

bool import_runner::is_running() const {
    return running.isRunning();
}

void import_runner::wait() {
    running.waitForFinished();
}
