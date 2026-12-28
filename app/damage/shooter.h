//
// What a bow or a bowgun can do to every option of a target_choice.
//

#ifndef MHFU_APP_SHOOTER_H
#define MHFU_APP_SHOOTER_H

#include <cstddef>
#include <functional>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "damage_result.h"
#include "mixed_fight.h"
#include "option_rates.h"
#include "target.h"

namespace user_data {
    struct shooter {
        // The best shots at the option in so many frames without the ones that are gone, all by name. Nothing when no shot can hit the part first or gets as high as it begins.
        std::function<std::optional<damage_result>(std::size_t option, double frames, const std::set<std::string>& gone)> usual;
        status_loads stock;
        std::vector<load_shot> loads; // the same as in the stock
        std::vector<std::vector<strong_hit>> strong; // by option, for a sleeping monster
    };

    // the first hit of a shot and the rest of it
    [[nodiscard]] strong_hit strong_shot(const damage_split& first, const damage_split& all, double frames);

    // whether the monster minds what the load builds up, poison without a kind
    [[nodiscard]] bool minds(const target& monster, std::optional<status_kind> kind);

    // a load of shots with so much of the status in each, by option
    [[nodiscard]] status_load load_of(std::optional<status_kind> kind, std::size_t supply, double setup, const load_shot& shot, const std::vector<double>& doses);
} // user_data

#endif //MHFU_APP_SHOOTER_H
