#include "limits_line.h"

#include <algorithm>
#include <format>
#include <set>

#include "common/string_tools.h"

namespace {
    std::string counted(const std::size_t count, const std::string& one) {
        return std::format("{} {}{} left out", count, one, count == 1 ? "" : "s");
    }
}

std::string notices::limits_line(const user_data::search_conditions& conditions, const std::vector<std::string>& default_excluded_pieces) {
    using util::string_tools;
    const data_structures::exclusions& excluded = conditions.get_excluded();
    std::vector<std::string> parts;
    if (excluded.get_min_rarity() != data_structures::exclusions::LOWEST_RARITY || excluded.get_max_rarity() != data_structures::exclusions::HIGHEST_RARITY) {
        parts.push_back(std::format("Rarity {}–{}", excluded.get_min_rarity(), excluded.get_max_rarity()));
    }
    std::set<std::string> defaults;
    for (const std::string& name : default_excluded_pieces) {
        defaults.insert(string_tools::fold_case(name));
    }
    const auto own = std::ranges::count_if(excluded.get_piece_names(), [&defaults](const std::string& name) { return !defaults.contains(string_tools::fold_case(name)); });
    if (own > 0) {
        parts.push_back(counted(static_cast<std::size_t>(own), "piece"));
    }
    if (!excluded.get_decoration_names().empty()) {
        parts.push_back(counted(excluded.get_decoration_names().size(), "decoration"));
    }
    if (!excluded.get_material_names().empty()) {
        parts.push_back(counted(excluded.get_material_names().size(), "material"));
    }
    if (conditions.get_max_negative_thresholds() != user_data::ANY_PENALTIES) {
        parts.push_back(std::format("Max penalties {}", conditions.get_max_negative_thresholds()));
    }
    if (conditions.is_only_reachable()) {
        parts.emplace_back("Only gear the hunter can get");
    }
    std::string line;
    for (const std::string& part : parts) {
        line += (line.empty() ? "" : " · ") + part;
    }
    return line;
}
