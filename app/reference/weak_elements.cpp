#include "weak_elements.h"

#include <algorithm>
#include <functional>

std::vector<std::pair<user_data::weapon_attribute, int>> user_data::elements_by_weakness(const std::vector<creature_part>& parts) {
    using enum weapon_attribute;
    std::vector<std::pair<weapon_attribute, int>> out;
    for (const weapon_attribute element : {fire, water, thunder, dragon, ice}) {
        int most = 0;
        for (const creature_part& part : parts) {
            most = std::max(most, part.get_share().get_element(element));
        }
        out.emplace_back(element, most);
    }
    std::ranges::stable_sort(out, std::ranges::greater{}, &std::pair<weapon_attribute, int>::second);
    return out;
}

std::vector<user_data::weapon_attribute> user_data::weakest_elements(const std::vector<creature_part>& parts) {
    const std::vector<std::pair<weapon_attribute, int>> all = elements_by_weakness(parts);
    std::vector<weapon_attribute> out;
    for (const auto& [element, share] : all) {
        if (share > 0 && share == all.front().second) {
            out.push_back(element);
        }
    }
    return out;
}
