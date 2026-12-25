#include "weapon_damage.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <stdexcept>
#include <vector>

namespace user_data {
    namespace {
        using data_structures::weapon_class;

        constexpr int attacks = 100;
        constexpr int blue = 4;

        //// from the code of the game
        // red, orange, yellow, green, blue, white, purple
        constexpr std::array<double, 7> attack_by_colour = {0.5, 0.75, 1.0, 1.125, 1.25, 1.3, 1.5};
        constexpr std::array<double, 7> element_by_colour = {0.25, 0.5, 0.75, 1.0, 1.0625, 1.125, 1.2};

        // powers of the arrows in percent, by the kind of a bow_shot
        const std::array<std::vector<int>, 15> arrows = {{{12}, {4, 12}, {3, 4, 12}, {2, 3, 4, 12}, {3, 3, 4, 12},
                                                          {4, 4, 5}, {5, 5, 6}, {4, 4, 5, 5, 5}, {4, 4, 5, 5, 6}, {5, 5, 5, 5, 6},
                                                          {6}, {6}, {6}, {6}, {6}}};
        constexpr int first_pierce = 10;
        constexpr std::array<int, 5> pierce_hits = {3, 4, 5, 5, 5};

        // by charge level, in tenths and in thousandths
        constexpr std::array<int, 4> attack_by_charge = {4, 10, 15, 17};
        constexpr std::array<int, 4> element_by_charge = {700, 850, 1000, 1125};

        constexpr int normal_2_power = 12;
        constexpr int bowgun_factor = 115;     // percent
        constexpr int critical_distance = 150; // percent, not for the element
        ////

        // the average of every attack of the class in percent of the attack
        double average_attack(const weapon_class kind) {
            switch (kind) {
                using enum weapon_class;
                case great_sword: return 385.0 / 6;
                case hammer: return 463.0 / 13;
                case lance: return 219.0 / 8;
                case sword_and_shield: return 126.0 / 9;
                case dual_blades: return 250.0 / 22;
                case long_sword: return 338.0 / 13;
                case hunting_horn: return 379.0 / 13;
                case gunlance: return 192.0 / 7;
                default: throw std::invalid_argument("not a blade");
            }
        }

        // each blade of a pair hits half the time with 0.7 of its element, 8 of the 22 attacks are the demon dance with 0.7 again
        double element_share(const weapon_class kind) {
            return kind == weapon_class::dual_blades ? 0.5 * 0.7 * (14 + 8 * 0.7) / 22 : 1.0;
        }

        int critical_percent(const int affinity) {
            return affinity > 0 ? 125 : 75;
        }

        // the game cuts the power of a shot before and after the distance, never below 1
        int from_critical_distance(const long long power) {
            return static_cast<int>(std::max(1LL, power) * critical_distance / 100);
        }

        // a plain and a critical shot by their chances
        template <typename Power>
        double expected(const int affinity, const Power& power_at) {
            const double chance = std::min(std::abs(affinity), 100) / 100.0;
            return power_at(100) * (1 - chance) + power_at(critical_percent(affinity)) * chance;
        }

        double shot_damage(const int attack, const int affinity, const int element, const bow_shot& shot, const std::size_t charge) {
            const std::size_t kind = static_cast<std::size_t>(shot.get_kind());
            const int hits = shot.get_kind() < first_pierce ? 1 : pierce_hits.at(kind - first_pierce);
            const int element_damage = element > 0 ? std::max(1, element * element_by_charge.at(charge) / 1000) : 0;
            double sum = 0;
            for (const int power : arrows.at(kind)) {
                sum += hits * (element_damage + expected(affinity, [&](const int percent) {
                    return from_critical_distance(static_cast<long long>(power) * attack * attack_by_charge.at(charge) * (100 + shot.get_bonus()) * percent / 10'000'000);
                }));
            }
            return sum;
        }
    }

    int blade_damage(const weapon_class kind, const int attack, const int affinity, const int element, const weapon_sharpness& sharpness, const int level, const bool sharp_sword) {
        const double power = average_attack(kind) / 100 * attack;
        const double element_power = element * element_share(kind);
        // Sharp Sword spares every other hit
        const double loss = sharp_sword ? 0.5 : 1.0;
        double sum = 0;
        for (int hit = 0; hit < attacks; hit++) {
            const double left = weapon_sharpness::length_at(level) - hit * loss;
            const auto found = std::ranges::find_if(sharpness.get_bounds(), [&](const int bound) { return bound >= left; });
            const std::size_t colour = std::min<std::size_t>(static_cast<std::size_t>(found - sharpness.get_bounds().begin()), attack_by_colour.size() - 1);
            // red has no critical hits, blue and better add to an affinity above 0
            const int added = affinity <= 0 || colour < blue ? 0 : colour == blue ? 5 : 10;
            const double critical = colour == 0 ? 1.0 : 1 + std::clamp(affinity + added, -100, 100) / 400.0;
            sum += power * attack_by_colour.at(colour) * critical + element_power * element_by_colour.at(colour);
        }
        return static_cast<int>(std::lround(sum));
    }

    int bow_damage(const int attack, const int affinity, const int element, const std::vector<bow_shot>& shots) {
        double best = 0;
        for (std::size_t charge = 0; charge < shots.size(); charge++) {
            best = std::max(best, shot_damage(attack, affinity, element, shots.at(charge), charge));
        }
        return static_cast<int>(std::lround(best * attacks));
    }

    int bowgun_damage(const int attack, const int affinity, const int shot_bonus) {
        const double one = expected(affinity, [&](const int percent) {
            return from_critical_distance(static_cast<long long>(normal_2_power) * attack * (100 + shot_bonus) * percent / 1'000'000) * bowgun_factor / 100;
        });
        return static_cast<int>(std::lround(one * attacks));
    }
} // user_data
