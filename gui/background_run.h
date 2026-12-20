//
// Work on a worker thread that reports back on the thread of its owner, the common body of the runners
//

#ifndef SETSMITH_BACKGROUND_RUN_H
#define SETSMITH_BACKGROUND_RUN_H

#include <exception>
#include <functional>
#include <memory>
#include <stdexcept>
#include <utility>

#include <QFuture>
#include <QMetaObject>
#include <QObject>
#include <QtConcurrent/QtConcurrentRun>

#include "notices/notice_text.h"
#include "notices/text_of.h"

template <class Progress, class Result>
class background_run {
private:
    QFuture<void> running;
    // replaced by every start, the worker writes into it until it ends
    std::unique_ptr<Progress> current;
    notices::notice_text last_error{"", ""};

public:
    background_run() = default;

    background_run(const background_run&) = delete;

    background_run& operator=(const background_run&) = delete;

    // stops and waits
    ~background_run() {
        stop();
        running.waitForFinished();
    }

    // a run still going is stopped and waited for; work runs on a worker thread with progress,
    // done gets the result on the thread of owner, an empty pointer when work threw
    void start(QObject* owner, std::unique_ptr<Progress> progress, std::function<Result(Progress&)> work,
               std::function<void(std::shared_ptr<const Result>)> done) {
        if (is_running()) {
            stop();
            wait();
        }
        current = std::move(progress);
        running = QtConcurrent::run([this, owner, work = std::move(work), done = std::move(done), progress = current.get()] {
            std::shared_ptr<const Result> result;
            notices::notice_text error("", "");
            try {
                result = std::make_shared<const Result>(work(*progress));
            }
            catch (const std::exception& exception) {
                error = notices::text_of(exception, notices::notice_subject::search);
            }
            catch (...) {
                error = notices::text_of(std::runtime_error("not a standard exception"), notices::notice_subject::search);
            }
            QMetaObject::invokeMethod(owner, [this, done, result, error] {
                last_error = error;
                done(result);
            }, Qt::QueuedConnection);
        });
    }

    void stop() {
        if (current != nullptr) {
            current->request_stop();
        }
    }

    void wait() {
        running.waitForFinished();
    }

    [[nodiscard]] bool is_running() const {
        return running.isRunning();
    }

    // nothing before the first run
    [[nodiscard]] const Progress* progress() const {
        return current.get();
    }

    // the text of the last failed run
    [[nodiscard]] const notices::notice_text& error() const {
        return last_error;
    }
};

#endif //SETSMITH_BACKGROUND_RUN_H
