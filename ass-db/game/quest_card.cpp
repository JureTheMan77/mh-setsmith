#include "quest_card.h"

#include <array>
#include <cstdint>
#include <format>
#include <set>
#include <stdexcept>
#include <utility>

namespace {
    // s16 sprite by map, 0x09A88B50 draws it in the middle of the card
    constexpr std::uint32_t zone_signs = 0x09AFF6E8;
    constexpr int sign_page = 14;
    constexpr int mark_page = 0;
    // immediate in 0x09A88870
    constexpr int parchment = 0xB0;
    // 0x09A88A08 draws them along both edges, an epic hunt has those of a hunt
    constexpr std::array<std::pair<const char*, int>, 6> type_signs{{{"slaying", 431}, {"gathering", 434}, {"hunting", 432}, {"hunting_other", 433}, {"special", 436}, {"treasure", 435}}};
}

void game::read_signs(const loaded_module& lobby, std::vector<map_sheet>& maps) {
    for (map_sheet& map : maps) {
        map.sign = lobby.s16(zone_signs + 2 * static_cast<std::uint32_t>(map.number));
        if (map.sign <= 0) {
            throw std::runtime_error(std::format("Map {} has no sign", map.number));
        }
    }
}

std::vector<game::card_picture> game::read_card_pictures(const std::string& eboot, const std::vector<rgba_image>& marks, const std::vector<rgba_image>& signs, const std::vector<map_sheet>& maps) {
    std::vector<card_picture> out = {{"parchment", read_sprite(eboot, marks, parchment, mark_page)}};
    for (const auto& [name, sprite] : type_signs) {
        out.push_back({name, read_sprite(eboot, signs, sprite, sign_page)});
    }
    std::set<int> zones;
    for (const map_sheet& map : maps) {
        if (zones.insert(map.sign).second) {
            out.push_back({std::format("zone_{}", map.sign), read_sprite(eboot, signs, map.sign, sign_page)});
        }
    }
    return out;
}
