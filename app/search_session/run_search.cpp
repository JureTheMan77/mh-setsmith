#include "run_search.h"

#include <utility>

#include "search_logic/exclusion_filter.h"
#include "search_logic/search.h"
#include "user_data/condition_tree.h"

namespace user_data {
    search_logic::search_request request_of(const search_conditions& conditions, search_logic::threshold_group condition) {
        return search_logic::search_request(std::move(condition), conditions.is_blademaster() ? search_logic::hunter_class::blademaster : search_logic::hunter_class::gunner,
                                            conditions.is_male() ? search_logic::hunter_sex::male : search_logic::hunter_sex::female)
            .with_weapon_decoration_slots(conditions.get_weapon_decoration_slots())
            .with_max_solutions(conditions.get_max_solutions())
            .with_max_negative_thresholds(conditions.get_max_negative_thresholds());
    }

    search_logic::search_result run_search(const search_conditions& conditions, const loaded_game& game, search_logic::search_listener& listener) {
        const data_structures::game_data data = search_logic::apply_exclusions(game.get_data(), game.get_recipes(), conditions.get_excluded());
        return search_logic::search::find_solutions(data, request_of(conditions, enabled_part(conditions.get_condition())), 0, listener);
    }
} // user_data
