#include "shot_flight.h"

#include <algorithm>
#include <numbers>
#include <string>

#include "flying_shot.h"

namespace user_data {
    flight ammo_flight(const ammo& one, const bowgun_stats& gun) {
        const flight& way = one.get_flight();
        return way.changed(gun.get_shot_speed(), 0, gun.get_shot_reach(), gun.get_shot_spread()).drifting(way.get_drift().changed(0, gun.get_shot_fall(), 0, gun.get_shot_sway()));
    }

    flight arrow_flight(const arrow& one, const int charge, const shell_deviation deviation, const move_book& book) {
        const auto skill = [&](const std::string& name) { return deviation == shell_deviation::usual ? 1 : book.get("precision." + name + (deviation == shell_deviation::down ? "_down" : "_up")); };
        const flight& way = one.get_flight();
        return way.changed(1, book.get("bow.arrow_speed", charge), 1, book.get("bow.arrow_spread", charge))
            .drifting(way.get_drift().changed(book.get("bow.arrow_fall", charge), book.get("bow.arrow_fall_spread", charge) * skill("arrow_fall"), book.get("bow.arrow_lift", charge),
                                              book.get("bow.arrow_sway", charge) * skill("arrow_sway")));
    }

    int reach_of(const flight& one) {
        constexpr double steepest = std::numbers::sqrt2 / 2; // the sine of 45 degrees, the game bends the back of the hunter about that far
        flying_shot shot({}, {one.get_speed() * steepest, one.get_speed() * steepest, 0}, one.get_drift());
        double highest = 0;
        for (int frame = 1; frame <= one.get_ranges().back().get_last_frame(); frame++) {
            shot.fly();
            highest = std::max(highest, shot.get_place().at(1));
        }
        return static_cast<int>(highest);
    }
} // user_data
