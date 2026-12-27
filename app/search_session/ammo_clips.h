//
// How much of a kind of ammo a bowgun loads at once, by its levels.
//

#ifndef MHFU_APP_AMMO_CLIPS_H
#define MHFU_APP_AMMO_CLIPS_H

#include <string>
#include <utility>
#include <vector>

#include "bowgun_stats.h"
#include "damage/shot_book.h"

namespace user_data {
    class ammo_clips {
    private:
        //// these fields cannot be changed
        std::string name;
        std::vector<int> clips;
        ////

    public:
        ammo_clips(std::string name, std::vector<int> clips) : name(std::move(name)), clips(std::move(clips)) {
        }

        // without the level
        [[nodiscard]] const std::string& get_name() const {
            return name;
        }

        // from level 1, 0 for one the bowgun does not load; one number for ammo without levels
        [[nodiscard]] const std::vector<int>& get_clips() const {
            return clips;
        }
    };

    // in the order of the game, without the ammo that needs a skill
    [[nodiscard]] std::vector<ammo_clips> ammo_clips_of(const bowgun_stats& bowgun, const shot_book& shots);
} // user_data

#endif //MHFU_APP_AMMO_CLIPS_H
