#include "fight_control.h"

#include <utility>

#include <QSettings>

namespace {
    const QString PAUSED = "fights/paused";
    constexpr int MOST_LOCKED = 10; // every time SQLite waits for 5 s
}

fight_control::fight_control(QSettings& settings, fight_source source, QObject* parent) : QObject(parent), settings(settings), runner(std::move(source)) {
    connect(&runner, &fight_runner::progress, this, [this](const int done, const int all) {
        piece = done;
        pieces = all;
        Q_EMIT changed();
    });
    connect(&runner, &fight_runner::finished, this, &fight_control::take);
}

void fight_control::set_game(const std::shared_ptr<const user_data::monster_list>& monsters, const std::filesystem::path& file) {
    stop_now();
    database = file;
    iso = iso_file::from(settings);
    queue.emplace(monsters->not_simulated(), monsters->get().size(), settings.value(PAUSED, false).toBool());
    queue->remember(chosen);
    pace = {};
    iso_missing = false;
    halted = false;
    locked_in_row = 0;
    go_on();
}

void fight_control::clear() {
    stop_now();
    queue.reset();
    runner.forget();
    Q_EMIT changed();
}

void fight_control::stop_now() {
    suspended = true;
    when_free = nullptr;
    runner.cancel();
    running.reset();
}

void fight_control::suspend(std::function<void()> when_free) {
    suspended = true;
    if (!running) {
        when_free();
        return;
    }
    this->when_free = std::move(when_free);
    advance();
}

void fight_control::go_on() {
    suspended = false;
    when_free = nullptr;
    advance();
}

void fight_control::choose(const std::optional<std::string>& monster) {
    chosen = monster;
    if (queue) {
        queue->choose(monster);
        advance();
    }
}

void fight_control::move_to_front(const std::string& monster) {
    if (queue) {
        queue->move_to_front(monster);
        advance();
    }
}

void fight_control::pause() {
    settings.setValue(PAUSED, true);
    if (queue) {
        queue->pause();
        advance();
    }
}

void fight_control::resume() {
    settings.remove(PAUSED);
    if (queue) {
        queue->resume();
        advance();
    }
}

void fight_control::retry() {
    halted = false;
    if (queue) {
        queue->retry();
    }
    resume();
}

void fight_control::use_iso(const iso_file& found) {
    iso = found;
    iso_missing = false;
    advance();
}

std::optional<std::string> fight_control::next() const {
    return queue && !iso_missing && !halted ? queue->wanted(running) : std::nullopt;
}

void fight_control::advance() {
    const std::optional<std::string> wanted = suspended ? std::nullopt : next();
    if (running) {
        if (wanted != running) {
            runner.stop();
        }
    }
    else if (wanted) {
        running = wanted;
        piece = 0;
        pieces = 0;
        runner.start(*iso, *wanted, database);
    }
    else {
        runner.forget();
    }
    Q_EMIT changed();
}

void fight_control::take(const fight_outcome& outcome) {
    running.reset();
    locked_in_row = outcome.get_end() == fight_end::locked ? locked_in_row + 1 : 0;
    switch (outcome.get_end()) {
    case fight_end::done:
        // another program may have done it, that tells nothing of the time
        if (pieces > 0) {
            pace.add(outcome.get_time());
        }
        queue->follow(outcome.get_monsters()->not_simulated());
        Q_EMIT simulated(outcome.get_monsters());
        break;
    case fight_end::stopped:
        break;
    case fight_end::no_iso:
        iso_missing = true;
        break;
    case fight_end::locked:
        if (locked_in_row < MOST_LOCKED) {
            break;
        }
        [[fallthrough]];
    case fight_end::cannot_go_on:
        halted = true;
        queue->fail(outcome.get_monster(), outcome.get_problem().get_sentence());
        break;
    case fight_end::failed:
        // no sentence tells what went wrong in the code of the game
        queue->fail(outcome.get_monster(), outcome.get_problem().get_details());
        break;
    }
    advance();
    if (when_free) {
        std::exchange(when_free, nullptr)();
    }
}

fight_view fight_control::view() const {
    fight_view out;
    if (!queue || queue->is_over()) {
        return out;
    }
    out.done = queue->get_done();
    out.all = queue->get_all();
    out.failed = queue->get_failed();
    if (const std::optional<std::string> wanted = next()) {
        out.state = fight_state::running;
        out.monster = *wanted;
        // it starts as soon as the last one has stopped
        if (wanted == running) {
            out.piece = piece;
            out.pieces = pieces;
        }
        out.left = pace.left(queue->get_waiting());
    }
    else if (iso_missing) {
        out.state = fight_state::no_iso;
    }
    else {
        out.state = halted || queue->get_waiting() == 0 ? fight_state::failed : fight_state::paused;
    }
    return out;
}
