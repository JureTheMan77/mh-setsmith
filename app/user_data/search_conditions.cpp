#include "search_conditions.h"

#include <format>
#include <set>

#include "common/string_tools.h"

namespace {
    std::vector<std::string> joined(std::vector<std::string> names, const std::vector<std::string>& more) {
        std::set<std::string> known;
        for (const std::string& name : names) {
            known.insert(util::string_tools::fold_case(name));
        }
        for (const std::string& name : more) {
            if (known.insert(util::string_tools::fold_case(name)).second) {
                names.push_back(name);
            }
        }
        return names;
    }
}

user_data::search_conditions user_data::search_conditions::with_condition(condition_group other) const {
    search_conditions out = *this;
    out.condition = std::move(other);
    return out;
}

user_data::search_conditions user_data::search_conditions::with_max_solutions(const std::uint32_t count) const {
    search_conditions out = *this;
    out.max_solutions = count;
    return out;
}

user_data::search_conditions user_data::search_conditions::with_only_reachable(const bool only) const {
    search_conditions out = *this;
    out.only_reachable = only;
    return out;
}

user_data::search_conditions user_data::search_conditions::with_left_out(const std::vector<std::string>& pieces, const std::vector<std::string>& decorations) const {
    search_conditions out = *this;
    out.excluded = data_structures::exclusions(joined(excluded.get_piece_names(), pieces), joined(excluded.get_decoration_names(), decorations), excluded.get_material_names(),
                                               excluded.get_min_rarity(), excluded.get_max_rarity());
    return out;
}

std::string user_data::search_conditions::suggested_name() const {
    return condition_text(condition);
}

std::string user_data::search_conditions::describe() const {
    return suggested_name() + "; " + hunter_text();
}

std::string user_data::search_conditions::hunter_text() const {
    std::string text = std::string(blademaster ? "blademaster" : "gunner") + ", " + (male ? "male" : "female") + ", ";
    if (!weapon_name.empty()) {
        return text + "weapon " + weapon_name;
    }
    return std::format("{}{} weapon slot{}", text, weapon_decoration_slots, weapon_decoration_slots == 1 ? "" : "s");
}
