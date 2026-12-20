#include "extra_runner.h"

#include <utility>

#include "search_session/find_extra.h"

extra_runner::extra_runner(QObject* parent) : QObject(parent) {
}

extra_runner::~extra_runner() = default;

void extra_runner::start(std::shared_ptr<const user_data::loaded_game> game, const user_data::search_conditions& conditions) {
    run([game = std::move(game), conditions](user_data::extra_progress& progress) { return user_data::find_extra_thresholds(conditions, *game, progress); });
}

void extra_runner::start_round(std::shared_ptr<const user_data::loaded_game> game, const user_data::search_conditions& conditions,
                               std::vector<std::vector<std::string>> candidates) {
    run([game = std::move(game), conditions, candidates = std::move(candidates)](user_data::extra_progress& progress) {
        return user_data::find_combinations(conditions, *game, candidates, progress);
    });
}

void extra_runner::run(std::function<user_data::extra_result(user_data::extra_progress&)> search) {
    background.start(this, std::make_unique<user_data::extra_progress>(), std::move(search),
                     [this](std::shared_ptr<const user_data::extra_result> result) { Q_EMIT finished(std::move(result)); });
}

void extra_runner::stop() {
    background.stop();
}

void extra_runner::wait() {
    background.wait();
}

bool extra_runner::is_running() const {
    return background.is_running();
}

const user_data::extra_progress* extra_runner::progress() const {
    return background.progress();
}

const notices::notice_text& extra_runner::error() const {
    return background.error();
}
