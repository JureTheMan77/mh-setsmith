//
// The values of a weapon as the game shows them.
//

#ifndef MHFU_APP_WEAPON_VALUES_H
#define MHFU_APP_WEAPON_VALUES_H

#include <array>
#include <optional>
#include <utility>
#include <vector>

#include "attribute_value.h"
#include "bow_shot.h"
#include "damage/damage_part.h"
#include "damage/weapon_damage.h"

namespace user_data {
    class weapon_values {
    private:
        //// these fields cannot be changed
        int attack;
        int affinity;
        int defence;
        std::vector<attribute_value> attributes;
        std::optional<std::array<int, 7>> sharpness; // the lengths of the colours, red first
        std::optional<int> reload; // 0 slowest to 9 fastest
        std::optional<int> recoil; // 0 strongest to 6 weakest
        std::vector<bow_shot> shots; // by charge level
        std::vector<damage_part> damage; // of a hundred attacks, the game does not show it
        ////

    public:
        weapon_values(const int attack, const int affinity, const int defence, std::vector<attribute_value> attributes, const std::optional<std::array<int, 7>>& sharpness,
                      const std::optional<int> reload, const std::optional<int> recoil, std::vector<bow_shot> shots,
                      std::vector<damage_part> damage)
            : attack(attack), affinity(affinity), defence(defence), attributes(std::move(attributes)), sharpness(sharpness), reload(reload), recoil(recoil), shots(std::move(shots)),
              damage(std::move(damage)) {
        }

        [[nodiscard]] int get_attack() const {
            return attack;
        }

        [[nodiscard]] int get_affinity() const {
            return affinity;
        }

        [[nodiscard]] int get_defence() const {
            return defence;
        }

        [[nodiscard]] const std::vector<attribute_value>& get_attributes() const {
            return attributes;
        }

        [[nodiscard]] const std::optional<std::array<int, 7>>& get_sharpness() const {
            return sharpness;
        }

        [[nodiscard]] std::optional<int> get_reload() const {
            return reload;
        }

        [[nodiscard]] std::optional<int> get_recoil() const {
            return recoil;
        }

        [[nodiscard]] const std::vector<bow_shot>& get_shots() const {
            return shots;
        }

        [[nodiscard]] int get_damage() const {
            return total_of(damage);
        }

        [[nodiscard]] const std::vector<damage_part>& get_damage_parts() const {
            return damage;
        }

        [[nodiscard]] bool operator==(const weapon_values&) const = default;
    };
} // user_data

#endif //MHFU_APP_WEAPON_VALUES_H
