//
// The break in a chain of attacks for a whetstone: the weapon is put away, sharpened and drawn with an attack.
//

#ifndef MHFU_APP_WHETSTONE_STOP_H
#define MHFU_APP_WHETSTONE_STOP_H

#include <utility>

#include "attacker.h"
#include "chain.h"
#include "move_book.h"
#include "target_part.h"

namespace user_data {
    class whetstone_stop {
    private:
        //// these fields cannot be changed
        chain before;
        double frames;
        chain after;
        ////

    public:
        whetstone_stop(chain before, const double frames, chain after) : before(std::move(before)), frames(frames), after(std::move(after)) {
        }

        // out of the chain until the weapon is away, with the blade as it was
        [[nodiscard]] const chain& get_before() const {
            return before;
        }

        // the whetstone alone
        [[nodiscard]] double get_frames() const {
            return frames;
        }

        // from the draw attack back to where the chain was left
        [[nodiscard]] const chain& get_after() const {
            return after;
        }

        [[nodiscard]] double get_all_frames() const {
            return before.get_frames() + frames + after.get_frames();
        }

        // what the stop takes from a fight that does so much damage in a frame
        [[nodiscard]] double lost_frames(const double rate) const {
            if (rate <= 0) {
                return 0; // nothing to lose
            }
            return get_all_frames() - (before.get_damage().get_total() + after.get_damage().get_total()) / rate;
        }
    };

    // The stop that costs the least of a fight with this rate, every unit of wear costs so many frames more.
    // The colour is the one after the whetstone. No spirit slashes, shells or demon mode in it.
    [[nodiscard]] whetstone_stop stop_for_whetstone(const attacker& weapon, const target_part& part, int worn_colour, int colour, const move_book& book, double rate, double frames_of_wear = 0);
} // user_data

#endif //MHFU_APP_WHETSTONE_STOP_H
