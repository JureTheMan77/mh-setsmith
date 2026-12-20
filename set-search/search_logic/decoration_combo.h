//
// one way to decorate a group set, found on its first members and valid for every member, since all share the profile
//

#ifndef MHFU_SET_SEARCH_DECORATION_COMBO_H
#define MHFU_SET_SEARCH_DECORATION_COMBO_H
#include <map>
#include <utility>

namespace search_logic {
    class decoration_combo {
    private:
        // decoration id, count
        std::map<int, int> equipped;
        std::map<int, int> plate;
        int free_1_slots = 0;
        int free_2_slots = 0;
        int free_3_slots = 0;
        int free_plate_slots = 0;
        // false when the pieces alone reach the thresholds, then the set keeps the slots it was built with
        bool decorated = false;
        // an upper bound of what the ranking skills add with these decorations, whatever else the members carry
        int defence_bonus = 0;

    public:
        decoration_combo(std::map<int, int> equipped_arg, std::map<int, int> plate_arg, const int free_1_slots_arg, const int free_2_slots_arg, const int free_3_slots_arg,
                         const int free_plate_slots_arg, const bool decorated_arg, const int defence_bonus_arg)
            : equipped(std::move(equipped_arg)), plate(std::move(plate_arg)), free_1_slots(free_1_slots_arg), free_2_slots(free_2_slots_arg), free_3_slots(free_3_slots_arg),
              free_plate_slots(free_plate_slots_arg), decorated(decorated_arg), defence_bonus(defence_bonus_arg) {
        }

        [[nodiscard]] const std::map<int, int>& get_equipped() const {
            return equipped;
        }

        [[nodiscard]] const std::map<int, int>& get_plate() const {
            return plate;
        }

        [[nodiscard]] int get_free_1_slots() const {
            return free_1_slots;
        }

        [[nodiscard]] int get_free_2_slots() const {
            return free_2_slots;
        }

        [[nodiscard]] int get_free_3_slots() const {
            return free_3_slots;
        }

        [[nodiscard]] int get_free_plate_slots() const {
            return free_plate_slots;
        }

        [[nodiscard]] bool is_decorated() const {
            return decorated;
        }

        [[nodiscard]] int get_defence_bonus() const {
            return defence_bonus;
        }
    };
} // search_logic

#endif //MHFU_SET_SEARCH_DECORATION_COMBO_H
