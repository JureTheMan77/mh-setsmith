//
// The best attacks and recitals of a blade on one part of the monster, each counted once.
//

#ifndef MHFU_APP_BLADE_PLANS_H
#define MHFU_APP_BLADE_PLANS_H

#include <map>
#include <set>
#include <tuple>
#include <utility>

#include "attacker.h"
#include "blade_bar.h"
#include "fight_plan.h"
#include "move_book.h"
#include "recital.h"
#include "target_part.h"

namespace user_data {
    class blade_plans {
    private:
        //// these fields cannot be changed
        const attacker& weapon; // all three outlive this
        const target_part& part;
        const move_book& book;
        blade_bar bar;
        int top;
        double sharpening;
        double restored;
        ////
        std::map<std::pair<int, std::set<int>>, fight_plan> plans;
        std::map<std::tuple<int, std::set<int>, std::set<int>>, recital> recitals;

    public:
        // invalid_argument without a blade
        blade_plans(const attacker& weapon, const target_part& part, const move_book& book);

        // the colour is 0 red to 6 purple, songs are the effects that last
        [[nodiscard]] const fight_plan& plan_of(int colour, const std::set<int>& songs);

        [[nodiscard]] const recital& recital_of(int colour, const std::set<int>& songs, const std::set<int>& played);

        [[nodiscard]] const blade_bar& get_bar() const {
            return bar;
        }

        // the best colour
        [[nodiscard]] int get_top() const {
            return top;
        }

        // the frames a whetstone takes
        [[nodiscard]] double get_sharpening() const {
            return sharpening;
        }

        // of the best colour by a whetstone
        [[nodiscard]] double get_restored() const {
            return restored;
        }
    };
} // user_data

#endif //MHFU_APP_BLADE_PLANS_H
