//
// A material the cost needs and how many of it the hunter has.
//

#ifndef MHFU_APP_MATERIAL_NEED_H
#define MHFU_APP_MATERIAL_NEED_H

#include <string>
#include <utility>

namespace user_data {
    class material_need {
    private:
        //// these fields cannot be changed
        int item_id;
        std::string name;
        int have;
        int need;
        ////

    public:
        material_need(const int item_id, std::string name, const int have, const int need)
            : item_id(item_id), name(std::move(name)), have(have), need(need) {
        }

        [[nodiscard]] int get_item_id() const {
            return item_id;
        }

        [[nodiscard]] const std::string& get_name() const {
            return name;
        }

        [[nodiscard]] int get_have() const {
            return have;
        }

        [[nodiscard]] int get_need() const {
            return need;
        }

        [[nodiscard]] bool is_covered() const {
            return have >= need;
        }
    };
} // user_data

#endif //MHFU_APP_MATERIAL_NEED_H
