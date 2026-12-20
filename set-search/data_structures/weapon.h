//
// one weapon of the game, as the cost of a path to it needs it
//

#ifndef MHFU_SET_SEARCH_WEAPON_H
#define MHFU_SET_SEARCH_WEAPON_H
#include <cstdint>
#include <string>
#include <utility>

#include "weapon_class.h"

namespace data_structures {
    class weapon {
    private:
        //// these fields cannot be changed
        int id;
        std::string name;
        // bows and bowguns, which gunners use
        bool ranged;
        // the stored price, the smithy asks for half of it
        std::uint32_t price;
        int decoration_slots;
        weapon_class kind;
        ////
    public:
        weapon(const int id, std::string name, const bool ranged, const std::uint32_t price, const int decoration_slots, const weapon_class kind)
            : id(id), name(std::move(name)), ranged(ranged), price(price), decoration_slots(decoration_slots), kind(kind) {
        }

        [[nodiscard]] int get_id() const {
            return id;
        }

        [[nodiscard]] const std::string& get_name() const {
            return name;
        }

        [[nodiscard]] bool is_ranged() const {
            return ranged;
        }

        [[nodiscard]] std::uint32_t get_price() const {
            return price;
        }

        [[nodiscard]] int get_decoration_slots() const {
            return decoration_slots;
        }

        [[nodiscard]] weapon_class get_class() const {
            return kind;
        }
    };
} // data_structures

#endif //MHFU_SET_SEARCH_WEAPON_H
