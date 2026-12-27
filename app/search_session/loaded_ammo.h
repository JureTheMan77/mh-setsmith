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
        bool from_skill;
        ////

    public:
        loaded_ammo(const int ammo_id, const int clip, const std::optional<rapid_fire>& rapid, const bool from_skill = false)
            : ammo_id(ammo_id), clip(clip), rapid(rapid), from_skill(from_skill) {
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

        // whether only a skill makes the bowgun load it
        [[nodiscard]] bool is_from_skill() const {
            return from_skill;
        }
    };
} // user_data

#endif //MHFU_APP_LOADED_AMMO_H
