//
// A kind of ammo a bowgun can load.
//

#ifndef MHFU_APP_LOADED_AMMO_H
#define MHFU_APP_LOADED_AMMO_H

#include <optional>

#include "rapid_fire.h"

namespace user_data {
    class loaded_ammo {
    private:
        //// these fields cannot be changed
        int ammo_id;
        int clip;
        std::optional<rapid_fire> rapid;
        ////

    public:
        loaded_ammo(const int ammo_id, const int clip, const std::optional<rapid_fire>& rapid) : ammo_id(ammo_id), clip(clip), rapid(rapid) {
        }

        // an id of AMMO
        [[nodiscard]] int get_ammo_id() const {
            return ammo_id;
        }

        // how many at once, without Capacity Up
        [[nodiscard]] int get_clip() const {
            return clip;
        }

        // nothing when it shoots one after another
        [[nodiscard]] const std::optional<rapid_fire>& get_rapid() const {
            return rapid;
        }
    };
} // user_data

#endif //MHFU_APP_LOADED_AMMO_H
