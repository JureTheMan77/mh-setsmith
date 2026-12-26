//
// A move of a weapon class. idle, dodge, hop and bounce are moves too.
//

#ifndef MHFU_APP_WEAPON_MOVE_H
#define MHFU_APP_WEAPON_MOVE_H

#include <string>
#include <utility>
#include <vector>

#include "move_hit.h"
#include "move_next.h"

namespace user_data {
    class weapon_move {
    private:
        //// these fields cannot be changed
        std::string name;
        std::string label;
        int spirit;
        bool bounces;
        std::vector<move_hit> hits;
        std::vector<move_next> next;
        ////

    public:
        weapon_move(std::string name, std::string label, const int spirit, const bool bounces, std::vector<move_hit> hits, std::vector<move_next> next)
            : name(std::move(name)), label(std::move(label)), spirit(spirit), bounces(bounces), hits(std::move(hits)), next(std::move(next)) {
        }

        [[nodiscard]] const std::string& get_name() const {
            return name;
        }

        // as the window shows it, empty for the idle stance and for charging
        [[nodiscard]] const std::string& get_label() const {
            return label;
        }

        // what it takes from the spirit gauge
        [[nodiscard]] int get_spirit() const {
            return spirit;
        }

        // whether a hard part stops it
        [[nodiscard]] bool can_bounce() const {
            return bounces;
        }

        // by time
        [[nodiscard]] const std::vector<move_hit>& get_hits() const {
            return hits;
        }

        [[nodiscard]] const std::vector<move_next>& get_next() const {
            return next;
        }
    };
} // user_data

#endif //MHFU_APP_WEAPON_MOVE_H
