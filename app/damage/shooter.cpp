#include "shooter.h"

#include <algorithm>

namespace user_data {
    strong_hit strong_shot(const damage_split& first, const damage_split& all, const double frames) {
        return {first.get_raw(), all.get_total() - first.get_raw(), frames};
    }

    bool minds(const target& monster, const std::optional<status_kind> kind) {
        return kind ? std::ranges::contains(monster.get_statuses(), *kind, &monster_status::get_kind) : monster.get_poison().has_value();
    }

    status_load load_of(const std::optional<status_kind> kind, const std::size_t supply, const double setup, const load_shot& shot, const std::vector<double>& doses) {
        status_load out = {kind, supply, shot.frames, setup, {}};
        for (std::size_t option = 0; option < doses.size(); option++) {
            const damage_split& damage = shot.damage.at(option);
            option_rates rates = {damage.get_raw() / shot.frames, damage.get_other() / shot.frames, damage.get_total() / shot.frames};
            (kind ? rates.doses.at(static_cast<std::size_t>(*kind)) : rates.poison) = dose_rate{doses.at(option) / shot.frames, shot.frames};
            out.rates.push_back(rates);
        }
        return out;
    }
} // user_data
