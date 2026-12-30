#include "weapon_in_set.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <initializer_list>
#include <optional>
#include <utility>
#include <vector>

#include "damage/added_shots.h"
#include "damage/hit.h"
#include "damage/low_health.h"
#include "damage/shell_deviation.h"
#include "damage/threshold_ids.h"

namespace user_data {
    namespace {
        using data_structures::weapon_class;
        using namespace threshold_ids;

        // more ids of SKILL_THRESHOLDS, the damage does not ask for them
        constexpr int sharpness_up = 29;
        constexpr int sharpness_down = 30;
        constexpr int stellar_hunter = 209; // attack and sharpness

        constexpr int highest_reload = 9;
        constexpr int highest_recoil = 6;
        constexpr int auto_reload_recoil = 1;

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

        int attack_with(const weapon_stats& stats, const std::set<int>& thresholds, const data_structures::bowgun_state& state) {
            return std::max(1, raw_attack(stats, state) + first_of(attack_bonuses, thresholds));
        }

        // the raw number of the game
        attribute_value attribute_with(const attribute_value& stored, const std::set<int>& thresholds) {
            float factor = 1.0F;
            if (thresholds.contains(is_status(stored.get_kind()) ? status_up : element_up)) {
                factor = is_status(stored.get_kind()) ? 1.125F : 1.2F;
            }
            return {stored.get_kind(), static_cast<int>(static_cast<float>(stored.get_value()) * factor)};
        }

        // 0x09B6ABC0 counts Shell Deviation Up before the barrel and Down after it
        bowgun_stats gun_with(const bowgun_stats& stored, const std::set<int>& thresholds, const data_structures::bowgun_state& state) {
            const shell_deviation deviation = deviation_with(thresholds);
            bowgun_stats out = deviation == shell_deviation::up ? stored.drifting(deviation_rules::fall_up, deviation_rules::sway_up) : stored;
            if (state.has(data_structures::bowgun_attachment::long_barrel) || state.has(data_structures::bowgun_attachment::power_barrel)) {
                out = out.with_barrel();
            }
            return deviation == shell_deviation::down ? out.drifting(deviation_rules::fall_down, deviation_rules::sway_down) : out;
        }

        int shot_bonus(const int kind, const std::set<int>& thresholds) {
            // Rapid, Scatter and Pierce
            constexpr std::array<bonus, 3> by_type = {{{normal_up, 10}, {pellet_up, 30}, {pierce_up, 10}}};
            const bonus& one = by_type.at(static_cast<std::size_t>(kind / 5));
            return thresholds.contains(one.first) || thresholds.contains(every_shot_up) ? one.second : 0;
        }

        weapon_values values_with(const weapon_stats& stats, const std::set<int>& thresholds, const data_structures::bowgun_state& state) {
            const int attack = raised_by_low_health(attack_with(stats, thresholds, state), thresholds) * stats.get_attack_factor() / 100;

            const int own_affinity = own_affinity_of(stats, thresholds);
            int affinity = own_affinity;
            std::optional<std::array<int, 7>> sharpness;
            if (stats.get_sharpness()) {
                const int level = sharpness_level(*stats.get_sharpness(), thresholds);
                sharpness = lengths_at(*stats.get_sharpness(), level);
                affinity += affinity_from_colour(colour_at(*stats.get_sharpness(), level), own_affinity);
            }

            std::vector<attribute_value> attributes;
            for (const attribute_value& stored : stats.get_attributes()) {
                attributes.emplace_back(stored.get_kind(), attribute_with(stored, thresholds).get_value() * 10);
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

            return {attack, affinity, stats.get_defence(), std::move(attributes), sharpness, reload, recoil, std::move(shots)};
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
                more_affinity = affinity_from_colour(colour, affinity) - affinity_from_colour(colour_at(*sharpness, sharpness->get_level()), affinity);
            }
        }
        return {values_with(stats, {}, state), values_with(stats, thresholds, state), change, colour, more_affinity};
    }

    attacker attacker_with(const weapon_stats& stats, const std::set<int>& thresholds, const data_structures::bowgun_state& state) {
        std::vector<attribute_value> attributes;
        for (const attribute_value& stored : stats.get_attributes()) {
            attributes.push_back(attribute_with(stored, thresholds));
        }
        const std::optional<weapon_sharpness> sharpness =
            stats.get_sharpness().transform([&](const weapon_sharpness& one) { return weapon_sharpness(sharpness_level(one, thresholds), one.get_bounds()); });
        const attacker out(stats.get_class(), attack_with(stats, thresholds, state), own_affinity_of(stats, thresholds), std::move(attributes), sharpness, thresholds, stats.get_shells(),
                           stats.get_notes());
        if (stats.get_bowgun()) {
            return out.with_gun(gun_with(*stats.get_bowgun(), thresholds, state), state.has(data_structures::bowgun_attachment::silencer), state.has(data_structures::bowgun_attachment::shield));
        }
        return stats.get_class() == weapon_class::bow ? out.with_bow(stats.get_shots(), stats.get_coatings()) : out;
    }

    bool changes_weapon(const int threshold, const weapon_class kind) {
        if (holds(attack_bonuses, threshold) || holds(affinity_bonuses, threshold) || fights_at_low_health({threshold})) {
            return true;
        }
        const auto one_of = [threshold](const std::initializer_list<int> skills) { return std::ranges::contains(skills, threshold); };
        // what spares the hunter an attack of the monster or heals sooner after it
        if (one_of({evade_1, evade_2, earplug, high_grade_earplug, low_wind, high_wind, dragon_wind, quake, quick_eating, recovery_up, recovery_down})) {
            return true;
        }
        const bool guards = kind == weapon_class::great_sword || kind == weapon_class::lance || kind == weapon_class::sword_and_shield || kind == weapon_class::gunlance;
        if (guards && one_of({guard_1, guard_2, guard_minus_1, guard_minus_2, guard_inc})) {
            return true;
        }
        // its shield is as good with every Guard skill
        if (kind == weapon_class::heavy_bowgun && threshold == guard_inc) {
            return true;
        }
        if (kind == weapon_class::bow || data_structures::is_bowgun(kind)) {
            if (holds(reload_bonuses, threshold) || one_of({auto_reload, capacity_up, normal_up, pierce_up, pellet_up, every_shot_up, status_up, element_up, deviation_down, deviation_up})) {
                return true;
            }
            return kind == weapon_class::bow ? one_of({focus, distracted, runner, flat_footed, constitution_1, constitution_2, constitution_minus_1, constitution_minus_2, poison_coating, paralysis_coating, sleep_coating, power_coating, close_coating}) : holds(recoil_bonuses, threshold) || adds_ammo(threshold) || one_of({gunnery_master, gunnery_king});
        }
        if (one_of({sharp_sword, blunt, sharpness_up, sharpness_down, esp, fast_sharpening, weak_sharpening, status_up, element_up, art_of_unsheathing})) {
            return true;
        }
        switch (kind) {
            case weapon_class::great_sword:
            case weapon_class::hammer:
            case weapon_class::long_sword: return one_of({focus, distracted});
            case weapon_class::dual_blades: return one_of({runner, flat_footed, constitution_1, constitution_2, constitution_minus_1, constitution_minus_2});
            case weapon_class::hunting_horn: return threshold == flute_expert;
            case weapon_class::gunlance: return one_of({capacity_up, gunnery_master, gunnery_king});
            default: return false;
        }
    }
} // user_data
