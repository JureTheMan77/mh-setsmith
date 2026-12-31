//
// The fights of one monster and its ways through the zones after an import without them, for the window program, which needs nothing of the model of the ISO.
//

#ifndef MHFU_ASS_DB_MONSTER_FIGHTS_H
#define MHFU_ASS_DB_MONSTER_FIGHTS_H

#include <filesystem>
#include <functional>
#include <memory>
#include <stop_token>
#include <string>

namespace game {
    class fight_sources;
}

namespace importer {
    struct fight_watch {
        std::function<void(int done, int all)> progress{}; // from the thread of the caller, never backwards
        std::stop_token stop{};
        std::function<void()> thread_started{}; // on every thread of the fights, must not throw
        unsigned int threads = 0; // 0 for one on every core
    };

    class monster_fights {
    private:
        //// these fields cannot be changed
        std::unique_ptr<const game::fight_sources> sources;
        ////

    public:
        // the ISO is open only while this reads it
        explicit monster_fights(const std::filesystem::path& iso);
        monster_fights(monster_fights&&) noexcept;
        monster_fights& operator=(monster_fights&&) noexcept;
        ~monster_fights();

        // Writes the fights and that the monster is done in one transaction, nothing for one that is done already.
        // throws import_stopped when it is asked to stop and invalid_argument for an unknown monster
        void simulate(const std::string& monster, const std::filesystem::path& database, const fight_watch& watch) const;
    };
}

#endif //MHFU_ASS_DB_MONSTER_FIGHTS_H
