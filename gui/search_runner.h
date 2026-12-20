//
// Runs a search on a worker thread and reports back on the thread of the window.
//

#ifndef SETSMITH_SEARCH_RUNNER_H
#define SETSMITH_SEARCH_RUNNER_H

#include <memory>

#include <QObject>
#include <QString>

#include "background_run.h"
#include "notices/notice_text.h"

#include "search_logic/search_result.h"
#include "search_session/live_results.h"
#include "search_session/loaded_game.h"
#include "user_data/search_conditions.h"

class search_runner : public QObject {
    Q_OBJECT

private:
    background_run<user_data::live_results, search_logic::search_result> background;

public:
    explicit search_runner(QObject* parent = nullptr);
    // stops and waits
    ~search_runner() override;

    // the game data stays alive until the search ends; a search still running is stopped and waited for, its finished comes first
    // and cannot be told from the finished of the new search, so a caller starts again only after it has seen the last finished
    void start(std::shared_ptr<const user_data::loaded_game> game, const user_data::search_conditions& conditions);
    void stop();
    void wait();
    [[nodiscard]] bool is_running() const;
    // nothing when no search ran
    [[nodiscard]] const user_data::live_results* live() const;
    // the text of the last failed search
    [[nodiscard]] const notices::notice_text& error() const;

Q_SIGNALS:
    // an empty pointer when the search threw, error() says why
    void finished(std::shared_ptr<const search_logic::search_result> result);
};

#endif //SETSMITH_SEARCH_RUNNER_H
