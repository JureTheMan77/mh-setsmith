#include "weapon_in_set.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <utility>
#include <vector>

#include "weapon_damage.h"

namespace user_data {
    namespace {
        using data_structures::weapon_class;

        // ids of SKILL_THRESHOLDS, the numbers the game itself asks for
        constexpr int sharpness_up = 29;
        constexpr int sharpness_down = 30;
        constexpr int sharp_sword = 27;
        constexpr int stellar_hunter = 209; // attack and sharpness
        constexpr int status_up = 67;
        constexpr int element_up = 68;
        constexpr int recoil_1 = 53;
        constexpr int recoil_2 = 54;
        constexpr int rapid_up = 55;
        constexpr int pierce_up = 56;
        constexpr int scatter_up = 57;
        constexpr int capacity_up = 170;
        constexpr int every_shot_up = 210;
        constexpr int auto_reload = 217;

        constexpr int highest_reload = 9;
        constexpr int highest_recoil = 6;
        constexpr int auto_reload_recoil = 1;
        constexpr int blue = 4;

        using bonus = std::pair<int, int>; // threshold and what it adds
        // the game takes the first one reached, they never add up
        constexpr std::array<bonus, 7> attack_bonuses = {{{78, 20}, {stellar_hunter, 20}, {76, 10}, {77, 15}, {79, -5}, {80, -10}, {81, -15}}};
        constexpr std::array<bonus, 6> affinity_bonuses = {{{32, 10}, {33, 20}, {34, 30}, {35, -5}, {36, -10}, {37, -15}}};
        constexpr std::array<bonus, 6> reload_bonuses = {{{47, 1}, {48, 2}, {49, 3}, {50, -1}, {51, -2}, {52, -3}}};
        constexpr std::array<bonus, 2> recoil_bonuses = {{{recoil_1, 2}, {recoil_2, 4}}};

        template <std::size_t count>
        int first_of(const std::array<bonus, count>& bonuses, const std::set<int>& thresholds) {
            const auto found = std::ranges::find_if(bonuses, [&](const bonus& one) { return thresholds.contains(one.first); });
            return found != bonuses.end() ? found->second : 0;
        }

        template <std::size_t count>
        bool holds(const std::array<bonus, count>& bonuses, const int threshold) {
            return std::ranges::contains(bonuses, threshold, &bonus::first);
        }

        int sharpness_level(const weapon_sharpness& sharpness, const std::set<int>& thresholds) {
            if (thresholds.contains(sharpness_up) || thresholds.contains(stellar_hunter)) {
                return std::min(sharpness.get_level() + 1, weapon_sharpness::highest_level);
            }
            return thresholds.contains(sharpness_down) ? std::max(sharpness.get_level() - 1, 0) : sharpness.get_level();
        }

        // the first colour that reaches the end of the bar
        int colour_at(const weapon_sharpness& sharpness, const int level) {
            const auto found = std::ranges::find_if(sharpness.get_bounds(), [&](const int bound) { return bound >= weapon_sharpness::length_at(level); });
            return found != sharpness.get_bounds().end() ? static_cast<int>(found - sharpness.get_bounds().begin()) : static_cast<int>(sharpness.get_bounds().size()) - 1;
        }

        // the game adds this without any skill, but only to an affinity above 0
        int affinity_of_colour(const int colour, const int affinity) {
            return affinity <= 0 || colour < blue ? 0 : colour == blue ? 5 : 10;
        }

        int own_affinity_of(const weapon_stats& stats, const std::set<int>& thresholds) {
            return stats.get_affinity() + first_of(affinity_bonuses, thresholds);
        }

        std::array<int, 7> lengths_at(const weapon_sharpness& sharpness, const int level) {
            std::array<int, 7> out{};
            int start = 0;
            for (std::size_t colour = 0; colour < out.size(); colour++) {
                const int end = std::min(sharpness.get_bounds().at(colour), weapon_sharpness::length_at(level));
                out.at(colour) = end - start;
                start = end;
            }
            return out;
        }

        int raw_attack(const weapon_stats& stats, const data_structures::bowgun_state& state) {
            using enum data_structures::bowgun_attachment;
            if (!stats.get_bowgun()) {
                return stats.get_attack();
            }
            const int barrel = state.has(power_barrel) ? stats.get_attack() / 10 : state.has(long_barrel) ? stats.get_attack() / 15 : 0;
            return stats.get_attack() + stats.get_bowgun()->get_stage_attack().at(static_cast<std::size_t>(state.get_stage())) + barrel;
        }

        int shown_attribute(const attribute_value& stored, const std::set<int>& thresholds) {
            float factor = 1.0F;
            if (thresholds.contains(is_status(stored.get_kind()) ? status_up : element_up)) {
                factor = is_status(stored.get_kind()) ? 1.125F : 1.2F;
            }
            return static_cast<int>(static_cast<float>(stored.get_value()) * factor) * 10;
        }

        // only dual blades have two attributes, and then each sword has its own
        std::vector<int> raw_elements(const std::vector<attribute_value>& shown) {
            std::vector<int> out;
            for (const attribute_value& one : shown) {
                out.push_back(is_status(one.get_kind()) ? 0 : one.get_value() / 10);
            }
            return out;
        }

        int shot_bonus(const int kind, const std::set<int>& thresholds) {
            // Rapid, Scatter and Pierce
            constexpr std::array<bonus, 3> by_type = {{{rapid_up, 10}, {scatter_up, 30}, {pierce_up, 10}}};
            const bonus& one = by_type.at(static_cast<std::size_t>(kind / 5));
            return thresholds.contains(one.first) || thresholds.contains(every_shot_up) ? one.second : 0;
        }

        weapon_values values_with(const weapon_stats& stats, const std::set<int>& thresholds, const data_structures::bowgun_state& state) {
            const int raw = std::max(1, raw_attack(stats, state) + first_of(attack_bonuses, thresholds));
            const int attack = raw * stats.get_attack_factor() / 100;

            const int own_affinity = own_affinity_of(stats, thresholds);
            int affinity = own_affinity;
            std::optional<std::array<int, 7>> sharpness;
            if (stats.get_sharpness()) {
                const int level = sharpness_level(*stats.get_sharpness(), thresholds);
                sharpness = lengths_at(*stats.get_sharpness(), level);
                affinity += affinity_of_colour(colour_at(*stats.get_sharpness(), level), own_affinity);
            }

            std::vector<attribute_value> attributes;
            for (const attribute_value& stored : stats.get_attributes()) {
                attributes.emplace_back(stored.get_kind(), shown_attribute(stored, thresholds));
            }

            std::optional<int> reload;
            std::optional<int> recoil;
            if (stats.get_bowgun()) {
                reload = std::clamp(stats.get_bowgun()->get_reload() + first_of(reload_bonuses, thresholds), 0, highest_reload);
                const int silencer = state.has(data_structures::bowgun_attachment::silencer) ? 1 : 0;
                recoil = thresholds.contains(auto_reload) ? auto_reload_recoil
                                                          : std::min(stats.get_bowgun()->get_recoil() + silencer + first_of(recoil_bonuses, thresholds), highest_recoil);
            }

            std::vector<bow_shot> shots;
            for (const bow_shot& shot : stats.get_shots()) {
                if (!shot.is_from_skill() || thresholds.contains(capacity_up)) {
                    shots.emplace_back(shot.get_kind(), shot.is_from_skill(), shot_bonus(shot.get_kind(), thresholds));
                }
            }

            std::vector<damage_part> damage;
            if (stats.get_sharpness()) {
                damage = blade_damage(stats.get_class(), raw, own_affinity, raw_elements(attributes), *stats.get_sharpness(), sharpness_level(*stats.get_sharpness(), thresholds),
                                      thresholds.contains(sharp_sword));
            }
            else if (stats.get_bowgun()) {
                damage = bowgun_damage(raw, own_affinity, shot_bonus(0, thresholds));
            }
            else {
                const std::vector<int> elements = raw_elements(attributes);
                damage = bow_damage(raw, own_affinity, elements.empty() ? 0 : elements.front(), shots);
            }
            return {attack, affinity, stats.get_defence(), std::move(attributes), sharpness, reload, recoil, std::move(shots), std::move(damage)};
        }
    }

    weapon_in_set weapon_with_skills(const weapon_stats& stats, const std::set<int>& thresholds, const data_structures::bowgun_state& state) {
        int change = 0;
        int colour = -1;
        int more_affinity = 0;
        if (const std::optional<weapon_sharpness>& sharpness = stats.get_sharpness()) {
            const int level = sharpness_level(*sharpness, thresholds);
            change = weapon_sharpness::length_at(level) - weapon_sharpness::length_at(sharpness->get_level());
            colour = colour_at(*sharpness, level);
            if (level > sharpness->get_level()) {
                const int affinity = own_affinity_of(stats, thresholds);
                more_affinity = affinity_of_colour(colour, affinity) - affinity_of_colour(colour_at(*sharpness, sharpness->get_level()), affinity);
            }
        }
        return {values_with(stats, {}, state), values_with(stats, thresholds, state), change, colour, more_affinity};
    }

    bool changes_weapon(const int threshold, const weapon_class kind) {
        if (holds(attack_bonuses, threshold) || holds(affinity_bonuses, threshold)) {
            return true;
        }
        if (kind == weapon_class::bow) {
            constexpr std::array bow_skills = {element_up, rapid_up, pierce_up, scatter_up, capacity_up, every_shot_up};
            return std::ranges::contains(bow_skills, threshold);
        }
        if (data_structures::is_bowgun(kind)) {
            return holds(reload_bonuses, threshold) || holds(recoil_bonuses, threshold) || threshold == auto_reload || threshold == rapid_up ||
                   threshold == every_shot_up;
        }
        constexpr std::array blade_skills = {sharp_sword, sharpness_up, sharpness_down, status_up, element_up};
        return std::ranges::contains(blade_skills, threshold);
    }
} // user_data
