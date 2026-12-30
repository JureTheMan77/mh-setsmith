//
// The best attacks and recitals of a blade on one part of the monster, each counted once.
//

#ifndef MHFU_APP_BLADE_PLANS_H
#define MHFU_APP_BLADE_PLANS_H

#include <map>
#include <optional>
#include <set>
#include <tuple>

#include "attacker.h"
#include "blade_bar.h"
#include "fight_plan.h"
#include "move_book.h"
#include "recital.h"
#include "step_book.h"
#include "target_part.h"
#include "whetstone_stop.h"
#include "whetstone_use.h"

namespace user_data {
    class blade_plans {
    private:
        //// these fields cannot be changed
        const attacker& weapon; // outlives this, as the book does
        const target_part part;
        const move_book& book;
        blade_bar bar;
        int top;
        int restored;
        double poison_of_hit;
        ////
        std::map<std::set<int>, step_book> steps; // by the songs
        std::map<std::tuple<int, std::set<int>, double>, fight_plan> plans;
        std::map<std::tuple<int, std::set<int>, std::set<int>>, recital> recitals;
        std::map<std::tuple<int, int, std::set<int>>, whetstone_stop> stops;
        std::optional<double> lost; // frames by a stop

        [[nodiscard]] const step_book& steps_with(const std::set<int>& songs);

        // the damage of a chain without the poison it was chosen with, by what the songs add
        [[nodiscard]] chain split(const chain& one, const std::set<int>& songs);

    public:
        // Invalid_argument without a blade. The attacks are chosen as if every hit did so much more damage, but it is in none of them.
        blade_plans(const attacker& weapon, const target_part& part, const move_book& book, double poison_of_hit = 0);

        // the colour is 0 red to 6 purple, songs are the effects that last, every unit of wear costs so many frames
        [[nodiscard]] const fight_plan& plan_of(int colour, const std::set<int>& songs, double frames_of_wear);

        // what a unit of the bar costs when the blade is sharpened so, nothing for a colour that is not brought back
        [[nodiscard]] double frames_of_wear(int colour, const whetstone_use& use);

        // with a blade that had the first colour and has the other one after the whetstone
        [[nodiscard]] const whetstone_stop& stop_of(int worn_colour, int colour, const std::set<int>& songs);

        [[nodiscard]] const recital& recital_of(int colour, const std::set<int>& songs, const std::set<int>& played);

        [[nodiscard]] const blade_bar& get_bar() const {
            return bar;
        }

        // the best colour
        [[nodiscard]] int get_top() const {
            return top;
        }

        // of the bar by a whetstone
        [[nodiscard]] int get_restored() const {
            return restored;
        }
    };
} // user_data

#endif //MHFU_APP_BLADE_PLANS_H
