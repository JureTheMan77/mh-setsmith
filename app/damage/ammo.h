//
// A kind of ammo a bowgun shoots.
//

#ifndef MHFU_APP_AMMO_H
#define MHFU_APP_AMMO_H

#include <optional>
#include <string>
#include <utility>

#include "blast.h"
#include "search_session/weapon_attribute.h"

namespace user_data {
    class ammo {
    private:
        //// these fields cannot be changed
        int id;
        std::string name;
        int power;
        std::optional<weapon_attribute> kind;
        int value;
        bool by_attack;
        int most_hits;
        bool ricochet;
        std::optional<int> carried;
        int recoil;
        int reload;
        bool critical_distance;
        blast explosion;
        ////

    public:
        ammo(const int id, std::string name, const int power, const std::optional<weapon_attribute> kind, const int value, const bool by_attack, const int most_hits, const bool ricochet,
             const std::optional<int> carried, const int recoil, const int reload, const bool critical_distance, const blast& explosion)
            : id(id), name(std::move(name)), power(power), kind(kind), value(value), by_attack(by_attack), most_hits(most_hits), ricochet(ricochet), carried(carried), recoil(recoil), reload(reload),
              critical_distance(critical_distance), explosion(explosion) {
        }

        [[nodiscard]] int get_id() const {
            return id;
        }

        [[nodiscard]] const std::string& get_name() const {
            return name;
        }

        // percent of the attack for each hit
        [[nodiscard]] int get_power() const {
            return power;
        }

        // the element or the status
        [[nodiscard]] std::optional<weapon_attribute> get_kind() const {
            return kind;
        }

        [[nodiscard]] int get_value() const {
            return value;
        }

        // whether the value is percent of the attack
        [[nodiscard]] bool is_by_attack() const {
            return by_attack;
        }

        // more than one when it goes through or spreads
        [[nodiscard]] int get_most_hits() const {
            return most_hits;
        }

        // whether the monster throws it back, so all the hits but the first can miss
        [[nodiscard]] bool is_ricochet() const {
            return ricochet;
        }

        // nothing when the hunter never runs out of it
        [[nodiscard]] std::optional<int> get_carried() const {
            return carried;
        }

        [[nodiscard]] int get_recoil() const {
            return recoil;
        }

        [[nodiscard]] int get_reload() const {
            return reload;
        }

        // whether it hits harder from the right distance
        [[nodiscard]] bool has_critical_distance() const {
            return critical_distance;
        }

        [[nodiscard]] const blast& get_blast() const {
            return explosion;
        }
    };
} // user_data

#endif //MHFU_APP_AMMO_H
