//
// Counts the damage of many weapons away from the window, on every core
//

#ifndef SETSMITH_DAMAGE_WORKER_H
#define SETSMITH_DAMAGE_WORKER_H

#include <atomic>
#include <memory>
#include <optional>
#include <set>
#include <utility>
#include <vector>

#include <QObject>

#include "background_run.h"
#include "data_structures/bowgun_state.h"
#include "search_session/loaded_game.h"
#include "search_session/weapon_damage.h"
#include "user_data/hunted_monster.h"

class damage_worker : public QObject {
    Q_OBJECT

public:
    // the weapon id and the state of a bowgun
    using job = std::pair<int, data_structures::bowgun_state>;
    using results = std::vector<user_data::weapon_damage>;

private:
    class stop_flag {
    private:
        std::atomic<bool> stopped = false;

    public:
        void request_stop() {
            stopped = true;
        }

        [[nodiscard]] bool is_stopped() const {
            return stopped;
        }
    };

    std::shared_ptr<const user_data::loaded_game> game;
    std::set<int> thresholds;
    std::optional<user_data::worn_defence> armor;
    // the last one asked for, what an earlier one still tells is thrown away
    int latest = 0;
    background_run<stop_flag, results> background;

public:
    // armor is the defence of the pieces, the hunter and each weapon add theirs; without it no health is counted
    damage_worker(std::shared_ptr<const user_data::loaded_game> game, std::set<int> thresholds, const std::optional<user_data::worn_defence>& armor, QObject* parent);

    // instead of what is still being counted; no monster for a name the game does not have
    void start(std::vector<job> weapons, const user_data::hunted_monster& monster);

    // nothing more is told
    void stop();

Q_SIGNALS:
    // of the last start, one for each weapon in the same order, nothing when it failed
    void counted(const std::shared_ptr<const damage_worker::results>& damage);
};

#endif //SETSMITH_DAMAGE_WORKER_H
