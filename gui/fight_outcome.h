//
// How the fights of one monster ended.
//

#ifndef SETSMITH_FIGHT_OUTCOME_H
#define SETSMITH_FIGHT_OUTCOME_H

#include <chrono>
#include <memory>
#include <string>
#include <utility>

#include "damage/monster_list.h"
#include "notices/notice_text.h"

enum class fight_end {
    done,
    stopped, // asked for, nothing is written
    locked, // another program has the game data, later it may do
    no_iso,
    failed, // this monster only
    cannot_go_on // would fail for the others too, as the game data that cannot be written
};

class fight_outcome {
private:
    //// these fields cannot be changed
    std::string monster;
    fight_end end;
    std::shared_ptr<const user_data::monster_list> monsters;
    notices::notice_text problem;
    std::chrono::duration<double> time;
    ////

public:
    fight_outcome(std::string monster, const fight_end end, std::shared_ptr<const user_data::monster_list> monsters, notices::notice_text problem, const std::chrono::duration<double> time)
        : monster(std::move(monster)), end(end), monsters(std::move(monsters)), problem(std::move(problem)), time(time) {
    }

    [[nodiscard]] const std::string& get_monster() const {
        return monster;
    }

    [[nodiscard]] fight_end get_end() const {
        return end;
    }

    // everyone as the game data has them now, only when it is done
    [[nodiscard]] const std::shared_ptr<const user_data::monster_list>& get_monsters() const {
        return monsters;
    }

    // empty when nothing failed
    [[nodiscard]] const notices::notice_text& get_problem() const {
        return problem;
    }

    [[nodiscard]] std::chrono::duration<double> get_time() const {
        return time;
    }
};

#endif //SETSMITH_FIGHT_OUTCOME_H
