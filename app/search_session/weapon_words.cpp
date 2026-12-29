#include "weapon_words.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <format>
#include <stdexcept>
#include <utility>

namespace user_data {
    namespace {
        template <std::size_t count>
        std::string name_at(const std::array<const char*, count>& names, const int index) {
            if (index < 0 || static_cast<std::size_t>(index) >= count) {
                throw std::out_of_range(std::format("The game has no weapon value {} among {}", index, count));
            }
            return names.at(static_cast<std::size_t>(index));
        }

        constexpr std::array coated = {"Power Coating", "Poison Coating", "Paralysis Coating", "Sleep Coating", "Close Range Coating", "Paint Coating"};
    }

    std::string attribute_name(const weapon_attribute kind) {
        constexpr std::array names = {"Fire", "Water", "Thunder", "Dragon", "Ice", "Poison", "Para", "Sleep"};
        return name_at(names, std::to_underlying(kind));
    }

    std::string reload_name(const int reload) {
        constexpr std::array names = {"Slowest", "Ultra Slow", "Super Slow", "Very Slow", "Slow", "Normal", "Fast", "Very Fast", "Super Fast", "Fastest"};
        return name_at(names, reload);
    }

    std::string recoil_name(const int recoil) {
        constexpr std::array names = {"Strongest", "Strong", "Moderate", "Light", "Weak", "Very Weak", "Weakest"};
        return name_at(names, recoil);
    }

    std::string shot_name(const int kind) {
        constexpr std::array names = {"Rapid", "Scatter", "Pierce"};
        if (kind < 0) {
            throw std::out_of_range(std::format("The game has no bow shot {}", kind));
        }
        return std::format("{} {}", name_at(names, kind / 5), kind % 5 + 1);
    }

    std::string shelling_name(const int kind, const int level) {
        constexpr std::array names = {"Normal", "Wide", "Long"};
        return std::format("{} Lv{}", name_at(names, kind), level);
    }

    std::string coating_name(const coating_kind kind) {
        constexpr std::array names = {"Power", "Poison", "Para", "Sleep", "Close Range", "Paint"};
        return name_at(names, std::to_underlying(kind));
    }

    std::string coating_item(const coating_kind kind) {
        constexpr std::array names = {"Power Coating", "Poison Coating", "ParalysisCoating", "Sleep Coating", "CloseRngCoating", "Paint Coating"};
        return name_at(names, std::to_underlying(kind));
    }

    std::string coated_shots(const coating_kind kind) {
        return name_at(coated, std::to_underlying(kind));
    }

    std::optional<coating_kind> coating_of(const std::string& shots) {
        const auto found = std::ranges::find(coated, shots);
        return found == coated.end() ? std::nullopt : std::optional(static_cast<coating_kind>(found - coated.begin()));
    }

    std::string class_name(const data_structures::weapon_class kind) {
        constexpr std::array names = {"Great Sword", "Heavy Bowgun", "Hammer", "Lance", "Sword & Shield", "Light Bowgun", "Dual Blades", "Long Sword", "Hunting Horn", "Gunlance", "Bow"};
        return name_at(names, std::to_underlying(kind));
    }

    std::string rank_name(const hunt_rank rank) {
        constexpr std::array names = {"Low rank", "High rank", "G rank"};
        return name_at(names, std::to_underlying(rank) - 1);
    }

    hunt_rank rank_of_weapon(const int rarity) {
        constexpr int last_of_low = 5;
        constexpr int last_of_high = 8;
        return rarity <= last_of_low ? hunt_rank::low : rarity <= last_of_high ? hunt_rank::high : hunt_rank::g;
    }
} // user_data
