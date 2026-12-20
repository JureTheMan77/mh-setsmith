#include "goal_content.h"

#include <algorithm>
#include <map>

#include "common/string_tools.h"

namespace {
    using util::string_tools;

    // the counts by folded name, so that the order and the case do not matter
    std::map<std::string, int> counted(const std::vector<user_data::saved_set::decoration_count>& decorations) {
        std::map<std::string, int> out;
        for (const auto& [name, count] : decorations) {
            out[string_tools::fold_case(name)] += count;
        }
        return out;
    }
}

namespace user_data {
    bool goal_content::is_same_set(const goal_content& other) const {
        const auto same = [](const std::string& left, const std::string& right) { return string_tools::fold_case(left) == string_tools::fold_case(right); };
        return blademaster == other.blademaster && male == other.male && std::ranges::equal(set.get_pieces(), other.set.get_pieces(), same)
            && counted(set.get_equipped_decorations()) == counted(other.set.get_equipped_decorations())
            && counted(set.get_plate_decorations()) == counted(other.set.get_plate_decorations()) && same(weapon_name, other.weapon_name);
    }
} // user_data
