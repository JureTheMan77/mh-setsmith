//
// Everything the fights of the monsters need of the ISO, so that it can be closed before they start.
//

#ifndef MHFU_ASS_DB_FIGHT_SOURCES_H
#define MHFU_ASS_DB_FIGHT_SOURCES_H

#include <string>
#include <vector>

#include "../iso/iso_image.h"
#include "game_data.h"
#include "loaded_module.h"
#include "monster_motion.h"

namespace game {
    class fight_sources {
    private:
        //// these fields cannot be changed
        loaded_module eboot;
        loaded_module task;
        loaded_module sub;
        std::vector<monster> monsters; // as the tables of the game tell them
        std::vector<monster_source> sources; // in the same order
        ////

    public:
        fight_sources(const iso::iso_image& image, const data& tables);

        [[nodiscard]] const std::vector<monster>& get_monsters() const {
            return monsters;
        }

        // the monsters with their fights, as read_motion
        [[nodiscard]] std::vector<monster> fight_all(const motion_watch& watch) const;
        // the one at that place of the list, the same as among all
        [[nodiscard]] monster fight_one(std::size_t number, const motion_watch& watch) const;
    };
}

#endif //MHFU_ASS_DB_FIGHT_SOURCES_H
