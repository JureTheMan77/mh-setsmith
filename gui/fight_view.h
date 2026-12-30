//
// How far the fights of the monsters are, all that the strip and the grid show.
//

#ifndef SETSMITH_FIGHT_VIEW_H
#define SETSMITH_FIGHT_VIEW_H

#include <chrono>
#include <cstddef>
#include <map>
#include <optional>
#include <string>

enum class fight_state {
    over, // every monster is done, or there is no game data
    running,
    paused,
    no_iso,
    failed // nothing goes on before the user tries again
};

struct fight_view {
    fight_state state = fight_state::over;
    std::string monster; // the one that runs, empty in every other state
    int piece = 0; // of its fights, 0 before the first one is done
    int pieces = 0;
    std::size_t done = 0;
    std::size_t all = 0;
    std::optional<std::chrono::duration<double>> left; // not known at first
    std::map<std::string, std::string> failed; // and why
};

#endif //SETSMITH_FIGHT_VIEW_H
