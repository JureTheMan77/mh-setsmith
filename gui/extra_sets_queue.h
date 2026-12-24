//
// Searches the sets behind the rows of the extra skills on a worker thread, one after another in the order they were asked for
//

#ifndef SETSMITH_EXTRA_SETS_QUEUE_H
#define SETSMITH_EXTRA_SETS_QUEUE_H

#include <cstddef>
#include <deque>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <QObject>

#include "background_run.h"
#include "notices/notice_text.h"

#include "search_session/extra_progress.h"
#include "search_session/extra_sets.h"
#include "search_session/loaded_game.h"
#include "user_data/search_conditions.h"

class extra_sets_queue : public QObject {
    Q_OBJECT

private:
    using work = std::function<user_data::extra_sets(user_data::extra_progress&)>;

    std::deque<std::pair<int, work>> waiting;
    // the ticket of the running search, nothing once it was cleared
    std::optional<int> running;
    // a cleared search still ends on its worker
    bool busy = false;
    int last_ticket = 0;
    // the last member: its worker ends before the rest is gone
    background_run<user_data::extra_progress, user_data::extra_sets> background;

    void start_next();
    void search_done(const std::shared_ptr<const user_data::extra_sets>& sets);

public:
    explicit extra_sets_queue(QObject* parent = nullptr);
    // stops and waits
    ~extra_sets_queue() override;

    // the ticket found comes back with; branch is an index into the branches of the condition
    int request(std::shared_ptr<const user_data::loaded_game> game, const user_data::search_conditions& conditions, const std::vector<std::string>& combination,
                std::size_t branch);

    // forgets every search, the running one is stopped and tells nothing
    void clear();

    // nothing runs and nothing waits
    [[nodiscard]] bool is_idle() const;

    // the text of the last failed search
    [[nodiscard]] const notices::notice_text& error() const;

Q_SIGNALS:
    // an empty pointer when the search threw, error() says why
    void found(int ticket, std::shared_ptr<const user_data::extra_sets> sets);
};

#endif //SETSMITH_EXTRA_SETS_QUEUE_H
