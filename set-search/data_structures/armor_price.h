//
// what the smithy and the Felyne need to know of an armor piece
//

#ifndef MHFU_SET_SEARCH_ARMOR_PRICE_H
#define MHFU_SET_SEARCH_ARMOR_PRICE_H

#include <cstdint>
#include <string>
#include <utility>

namespace data_structures {
    class armor_price {
    private:
        //// these fields cannot be changed
        int id;
        std::string name;
        std::uint32_t price; // as stored, the smithy charges half of it
        int defence; // before any upgrade
        ////

    public:
        armor_price(const int id, std::string name, const std::uint32_t price, const int defence)
            : id(id), name(std::move(name)), price(price), defence(defence) {
        }

        [[nodiscard]] int get_id() const {
            return id;
        }

        [[nodiscard]] const std::string& get_name() const {
            return name;
        }

        [[nodiscard]] std::uint32_t get_price() const {
            return price;
        }

        [[nodiscard]] int get_defence() const {
            return defence;
        }
    };
} // data_structures

#endif //MHFU_SET_SEARCH_ARMOR_PRICE_H
