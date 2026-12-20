//
// Searches the extra thresholds on a worker thread and reports back on the thread of the window.
//

#ifndef SETSMITH_EXTRA_RUNNER_H
#define SETSMITH_EXTRA_RUNNER_H

#include <functional>
#include <memory>
#include <string>
#include <vector>

#include <QObject>
#include <QString>

#include "background_run.h"
#include "notices/notice_text.h"

#include "search_session/extra_progress.h"
#include "search_session/extra_result.h"
#include "search_session/loaded_game.h"
#include "user_data/search_conditions.h"

class extra_runner : public QObject {
    Q_OBJECT

private:
    background_run<user_data::extra_progress, user_data::extra_result> background;

    void run(std::function<user_data::extra_result(user_data::extra_progress&)> search);

public:
    explicit extra_runner(QObject* parent = nullptr);
    // stops and waits
    ~extra_runner() override;

    // a run still going is stopped and waited for, its finished comes first
    void start(std::shared_ptr<const user_data::loaded_game> game, const user_data::search_conditions& conditions);

    // a later round: these combinations with the conditions of the first one
    void start_round(std::shared_ptr<const user_data::loaded_game> game, const user_data::search_conditions& conditions,
                     std::vector<std::vector<std::string>> candidates);
    void stop();
    void wait();
    [[nodiscard]] bool is_running() const;
    // nothing before the first run
    [[nodiscard]] const user_data::extra_progress* progress() const;
    // the text of the last failed run
    [[nodiscard]] const notices::notice_text& error() const;

Q_SIGNALS:
    // an empty pointer when the run threw, error() says why
    void finished(std::shared_ptr<const user_data::extra_result> result);
};

#endif //SETSMITH_EXTRA_RUNNER_H
