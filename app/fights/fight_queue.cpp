#include "fight_queue.h"

#include <algorithm>
#include <iterator>
#include <utility>

namespace fights {
    fight_queue::fight_queue(std::vector<std::string> waiting, const std::size_t all, const bool paused) : by_name(waiting), waiting(std::move(waiting)), all(all), paused(paused) {
    }

    std::optional<std::string> fight_queue::wanted(const std::optional<std::string>& running) const {
        if (urgent) {
            return urgent;
        }
        if (paused || waiting.empty()) {
            return std::nullopt;
        }
        return running && is_waiting(*running) ? running : waiting.front();
    }

    void fight_queue::remember(const std::optional<std::string>& monster) {
        last_choice = monster;
        if (monster) {
            move_to_front(*monster);
        }
    }

    void fight_queue::choose(const std::optional<std::string>& monster) {
        if (monster == last_choice) {
            return;
        }
        remember(monster);
        urgent = monster && is_waiting(*monster) ? monster : std::nullopt;
    }

    void fight_queue::move_to_front(const std::string& monster) {
        if (const auto found = std::ranges::find(waiting, monster); found != waiting.end()) {
            std::rotate(waiting.begin(), found, found + 1);
        }
    }

    void fight_queue::pause() {
        paused = true;
        urgent.reset();
    }

    void fight_queue::resume() {
        paused = false;
    }

    void fight_queue::finish(const std::string& monster) {
        failed.erase(monster);
        leave(monster);
    }

    void fight_queue::follow(const std::vector<std::string>& not_simulated) {
        for (const std::string& one : by_name) {
            if (!std::ranges::contains(not_simulated, one)) {
                finish(one);
            }
        }
        std::ranges::copy_if(not_simulated, std::back_inserter(waiting), [&](const std::string& one) { return !is_waiting(one) && !failed.contains(one); });
        by_name = not_simulated;
    }

    void fight_queue::fail(const std::string& monster, std::string why) {
        if (is_waiting(monster)) {
            leave(monster);
            failed.emplace(monster, std::move(why));
        }
    }

    void fight_queue::retry() {
        std::vector<std::string> again;
        std::ranges::copy_if(by_name, std::back_inserter(again), [&](const std::string& one) { return failed.contains(one); });
        waiting.insert(waiting.begin(), again.begin(), again.end());
        failed.clear();
    }

    bool fight_queue::is_waiting(const std::string& monster) const {
        return std::ranges::contains(waiting, monster);
    }

    void fight_queue::leave(const std::string& monster) {
        std::erase(waiting, monster);
        if (urgent == monster) {
            urgent.reset();
        }
    }
} // fights
