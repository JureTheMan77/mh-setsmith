#include "named_choices.h"

#include <algorithm>
#include <utility>

#include "common/string_tools.h"

namespace {
    std::pair<int, std::string> order_of(const user_data::named_row_way& way) {
        return {std::to_underlying(way.get_kind()), util::string_tools::fold_case(way.get_row_name())};
    }
}

namespace user_data {
    named_choices::named_choices(const std::vector<named_row_way>& ways, std::map<std::string, data_structures::bowgun_state> bowgun_targets)
        : bowgun_targets(std::move(bowgun_targets)) {
        for (const named_row_way& way : ways) {
            *this = with_way(way);
        }
    }

    named_choices named_choices::with_way(named_row_way way) const {
        named_choices out = *this;
        const std::pair<int, std::string> key = order_of(way);
        const auto place = std::ranges::lower_bound(out.ways, key, {}, order_of);
        if (place != out.ways.end() && order_of(*place) == key) {
            *place = std::move(way);
        }
        else {
            out.ways.insert(place, std::move(way));
        }
        return out;
    }

    named_choices named_choices::with_bowgun_target(const std::string& weapon, data_structures::bowgun_state target) const {
        named_choices out = *this;
        out.bowgun_targets.insert_or_assign(weapon, std::move(target));
        return out;
    }
} // user_data
