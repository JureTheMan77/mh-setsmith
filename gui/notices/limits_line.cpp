#include "limits_line.h"

#include <algorithm>
#include <set>

#include <QStringList>

#include "common/string_tools.h"

QString limits_line(const user_data::search_conditions& conditions, const std::vector<std::string>& default_excluded_pieces) {
    using util::string_tools;
    const data_structures::exclusions& excluded = conditions.get_excluded();
    QStringList parts;
    if (excluded.get_min_rarity() != data_structures::exclusions::LOWEST_RARITY || excluded.get_max_rarity() != data_structures::exclusions::HIGHEST_RARITY) {
        parts << qtTrId("limits.rarity").arg(excluded.get_min_rarity()).arg(excluded.get_max_rarity());
    }
    std::set<std::string> defaults;
    for (const std::string& name : default_excluded_pieces) {
        defaults.insert(string_tools::fold_case(name));
    }
    const auto own = std::ranges::count_if(excluded.get_piece_names(), [&defaults](const std::string& name) { return !defaults.contains(string_tools::fold_case(name)); });
    if (own > 0) {
        parts << qtTrId("limits.pieces", static_cast<int>(own));
    }
    if (!excluded.get_decoration_names().empty()) {
        parts << qtTrId("limits.decorations", static_cast<int>(excluded.get_decoration_names().size()));
    }
    if (!excluded.get_material_names().empty()) {
        parts << qtTrId("limits.materials", static_cast<int>(excluded.get_material_names().size()));
    }
    if (conditions.get_max_negative_thresholds() != user_data::ANY_PENALTIES) {
        parts << qtTrId("limits.max-penalties").arg(conditions.get_max_negative_thresholds());
    }
    if (conditions.is_only_reachable()) {
        parts << qtTrId("search.only-obtainable");
    }
    return parts.join(" · ");
}
