//
// an item and how many of it a step needs
//

#ifndef MHFU_SET_SEARCH_MATERIAL_AMOUNT_H
#define MHFU_SET_SEARCH_MATERIAL_AMOUNT_H
#include <string>
#include <utility>

namespace data_structures {
    class material_amount {
    private:
        //// these fields cannot be changed
        int item_id;
        std::string item_name;
        int amount;
        ////
    public:
        material_amount(const int item_id, std::string item_name, const int amount)
            : item_id(item_id), item_name(std::move(item_name)), amount(amount) {
        }

        [[nodiscard]] int get_item_id() const {
            return item_id;
        }

        [[nodiscard]] const std::string& get_item_name() const {
            return item_name;
        }

        [[nodiscard]] int get_amount() const {
            return amount;
        }
    };
} // data_structures

#endif //MHFU_SET_SEARCH_MATERIAL_AMOUNT_H
