#include "ammo_clips.h"

#include <algorithm>

std::vector<user_data::ammo_clips> user_data::ammo_clips_of(const bowgun_stats& bowgun, const shot_book& shots) {
    std::vector<std::pair<std::string, std::vector<int>>> found;
    for (const ammo& kind : shots.get_kinds()) {
        const std::string name = kind.get_name().substr(0, kind.get_name().find(" Lv"));
        // the levels follow each other
        if (found.empty() || found.back().first != name) {
            found.emplace_back(name, std::vector<int>());
        }
        const auto loaded = std::ranges::find_if(bowgun.get_ammo(), [&kind](const loaded_ammo& one) { return one.get_ammo_id() == kind.get_id() && !one.is_from_skill(); });
        found.back().second.push_back(loaded != bowgun.get_ammo().end() ? loaded->get_clip() : 0);
    }
    std::vector<ammo_clips> out;
    for (auto& [name, clips] : found) {
        if (std::ranges::any_of(clips, [](const int clip) { return clip > 0; })) {
            out.emplace_back(std::move(name), std::move(clips));
        }
    }
    return out;
}
