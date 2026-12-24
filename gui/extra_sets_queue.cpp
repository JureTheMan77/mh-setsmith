#include "extra_sets_queue.h"

#include "search_session/find_extra.h"

extra_sets_queue::extra_sets_queue(QObject* parent) : QObject(parent) {
}

extra_sets_queue::~extra_sets_queue() = default;

int extra_sets_queue::request(std::shared_ptr<const user_data::loaded_game> game, const user_data::search_conditions& conditions,
                              const std::vector<std::string>& combination, const std::size_t branch) {
    waiting.emplace_back(++last_ticket, [game = std::move(game), conditions, combination, branch](user_data::extra_progress& progress) {
        return user_data::find_extra_sets(conditions, *game, combination, branch, progress);
    });
    start_next();
    return last_ticket;
}

void extra_sets_queue::start_next() {
    if (busy || waiting.empty()) {
        return;
    }
    auto [ticket, search] = std::move(waiting.front());
    waiting.pop_front();
    running = ticket;
    busy = true;
    background.start(this, std::make_unique<user_data::extra_progress>(), std::move(search),
                     [this](const std::shared_ptr<const user_data::extra_sets>& sets) { search_done(sets); });
}

void extra_sets_queue::search_done(const std::shared_ptr<const user_data::extra_sets>& sets) {
    busy = false;
    const std::optional<int> ticket = std::exchange(running, std::nullopt);
    if (ticket.has_value()) {
        // error() is of this search until the next one ends
        Q_EMIT found(*ticket, sets);
    }
    start_next();
}

void extra_sets_queue::clear() {
    waiting.clear();
    running.reset();
    background.stop();
}

bool extra_sets_queue::is_idle() const {
    return !busy && waiting.empty();
}

const notices::notice_text& extra_sets_queue::error() const {
    return background.error();
}
