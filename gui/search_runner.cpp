#include "search_runner.h"

#include <utility>

#include "search_session/run_search.h"

search_runner::search_runner(QObject* parent) : QObject(parent) {
}

search_runner::~search_runner() = default;

void search_runner::start(std::shared_ptr<const user_data::loaded_game> game, const user_data::search_conditions& conditions) {
    background.start(this, std::make_unique<user_data::live_results>(conditions.get_max_solutions()),
                     [game = std::move(game), conditions](user_data::live_results& live) { return user_data::run_search(conditions, *game, live); },
                     [this](std::shared_ptr<const search_logic::search_result> result) { Q_EMIT finished(std::move(result)); });
}

void search_runner::stop() {
    background.stop();
}

void search_runner::wait() {
    background.wait();
}

bool search_runner::is_running() const {
    return background.is_running();
}

const user_data::live_results* search_runner::live() const {
    return background.progress();
}

const notices::notice_text& search_runner::error() const {
    return background.error();
}
