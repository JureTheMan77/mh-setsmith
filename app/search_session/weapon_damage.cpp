#include "weapon_damage.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <functional>
#include <ranges>
#include <stdexcept>
#include <utility>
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

        // every hit of dual blades has 0.7 of the element, 8 of the 22 attacks are the demon dance with 0.7 again
        double element_share(const weapon_class kind) {
            return kind == weapon_class::dual_blades ? 0.7 * (14 + 8 * 0.7) / 22 : 1.0;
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

        // what the damage is after each step of the calculation
        class running_parts {
        private:
            std::vector<damage_part> parts;
            int so_far = 0;

        public:
            // the sums are rounded, so the parts add up to the whole
            void reach(const damage_source source, const double sum, std::vector<int> facts = {}) {
                const int now = static_cast<int>(std::lround(sum));
                if (now != so_far) {
                    parts.emplace_back(source, now - so_far, std::move(facts));
                }
                so_far = now;
            }

            [[nodiscard]] int get_total() const {
                return so_far;
            }

            [[nodiscard]] std::vector<damage_part> take() && {
                return std::move(parts);
            }
        };

        running_parts shot_parts(const int attack, const int affinity, const int element, const bow_shot& shot, const std::size_t charge) {
            const std::size_t kind = static_cast<std::size_t>(shot.get_kind());
            const int hits = shot.get_kind() < first_pierce ? 1 : pierce_hits.at(kind - first_pierce);
            const int element_damage = element > 0 ? std::max(1, element * element_by_charge.at(charge) / 1000) : 0;
            double near = 0;
            double plain = 0;
            double with_critical = 0;
            double whole = 0;
            for (const int power : arrows.at(kind)) {
                const auto power_at = [&](const int percent) {
                    return static_cast<long long>(power) * attack * attack_by_charge.at(charge) * (100 + shot.get_bonus()) * percent / 10'000'000;
                };
                const double one = expected(affinity, [&](const int percent) { return from_critical_distance(power_at(percent)); });
                near += hits * static_cast<double>(std::max(1LL, power_at(100)));
                plain += hits * from_critical_distance(power_at(100));
                with_critical += hits * one;
                whole += hits * (element_damage + one);
            }
            running_parts out;
            out.reach(damage_source::arrows, near * attacks, {static_cast<int>(charge) + 1, attack});
            out.reach(damage_source::critical_distance, plain * attacks);
            out.reach(damage_source::critical_hits, with_critical * attacks, {affinity, affinity});
            out.reach(damage_source::element, whole * attacks, {1000, element});
            return out;
        }
    }

    int total_of(const std::vector<damage_part>& parts) {
        return std::ranges::fold_left(parts | std::views::transform(&damage_part::get_amount), 0, std::plus{});
    }

    std::vector<damage_part> blade_damage(const weapon_class kind, const int attack, const int affinity, const std::vector<int>& elements, const weapon_sharpness& sharpness,
                                          const int level, const bool sharp_sword) {
        const double element = elements.empty() ? 0 : std::ranges::fold_left(elements, 0.0, std::plus{}) / static_cast<double>(elements.size());
        const double power = average_attack(kind) / 100 * attack;
        const double element_power = element * element_share(kind);
        // Sharp Sword spares every other hit
        const double loss = sharp_sword ? 0.5 : 1.0;
        std::vector<int> hits_by_colour(attack_by_colour.size());
        double with_colour = 0;
        double with_critical = 0;
        double whole = 0;
        // of the hits that can be critical
        int lowest = 100;
        int highest = -100;
        for (int hit = 0; hit < attacks; hit++) {
            const double left = weapon_sharpness::length_at(level) - hit * loss;
            const auto found = std::ranges::find_if(sharpness.get_bounds(), [&](const int bound) { return bound >= left; });
            const std::size_t colour = std::min<std::size_t>(static_cast<std::size_t>(found - sharpness.get_bounds().begin()), attack_by_colour.size() - 1);
            // red has no critical hits, blue and better add to an affinity above 0
            const int added = affinity <= 0 || colour < blue ? 0 : colour == blue ? 5 : 10;
            const int chance = std::clamp(affinity + added, -100, 100);
            const double critical = colour == 0 ? 1.0 : 1 + chance / 400.0;
            if (colour > 0) {
                lowest = std::min(lowest, chance);
                highest = std::max(highest, chance);
            }
            hits_by_colour.at(colour)++;
            with_colour += power * attack_by_colour.at(colour);
            with_critical += power * attack_by_colour.at(colour) * critical;
            whole += power * attack_by_colour.at(colour) * critical + element_power * element_by_colour.at(colour);
        }
        running_parts out;
        out.reach(damage_source::attack, power * attacks, {static_cast<int>(std::lround(average_attack(kind) * 10)), attack});
        out.reach(damage_source::sharpness, with_colour, std::move(hits_by_colour));
        out.reach(damage_source::critical_hits, with_critical, {lowest, highest});
        std::vector<int> element_facts = {static_cast<int>(std::lround(element_share(kind) * 1000))};
        element_facts.append_range(elements);
        out.reach(damage_source::element, whole, std::move(element_facts));
        return std::move(out).take();
    }

    std::vector<damage_part> bow_damage(const int attack, const int affinity, const int element, const std::vector<bow_shot>& shots) {
        running_parts best;
        for (std::size_t charge = 0; charge < shots.size(); charge++) {
            if (running_parts one = shot_parts(attack, affinity, element, shots.at(charge), charge); one.get_total() > best.get_total()) {
                best = std::move(one);
            }
        }
        return std::move(best).take();
    }

    std::vector<damage_part> bowgun_damage(const int attack, const int affinity, const int shot_bonus) {
        const auto power_at = [&](const int percent) { return static_cast<long long>(normal_2_power) * attack * (100 + shot_bonus) * percent / 1'000'000; };
        const auto near = [&](const int percent) { return from_critical_distance(power_at(percent)); };
        running_parts out;
        out.reach(damage_source::normal_shot, static_cast<double>(std::max(1LL, power_at(100))) * attacks, {attack});
        out.reach(damage_source::critical_distance, static_cast<double>(near(100)) * attacks);
        out.reach(damage_source::critical_hits, expected(affinity, near) * attacks, {affinity, affinity});
        out.reach(damage_source::bowgun, expected(affinity, [&](const int percent) { return near(percent) * bowgun_factor / 100; }) * attacks);
        return std::move(out).take();
    }
} // user_data
