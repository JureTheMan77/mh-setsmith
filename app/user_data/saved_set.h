//
// one found armor set by name: the pieces, the decorations and the thresholds it reached
//

#ifndef MHFU_APP_SAVED_SET_H
#define MHFU_APP_SAVED_SET_H
#include <array>
#include <string>
#include <utility>
#include <vector>

namespace user_data {
    class saved_set {
    public:
        // decoration name and how many of it
        using decoration_count = std::pair<std::string, int>;

    private:
        // helmet, plate, gauntlets, waist, leggings
        std::array<std::string, 5> pieces;
        int weapon_decoration_slots;
        std::vector<decoration_count> equipped_decorations;
        // only with Torso Inc, the plate's decorations count twice or more
        std::vector<decoration_count> plate_decorations;
        // where the search left room, the text of a set shows it and the counts alone do not decide it
        int free_1_slots;
        int free_2_slots;
        int free_3_slots;
        int free_plate_slots;
        std::vector<std::string> reached_thresholds;

    public:
        saved_set(std::array<std::string, 5> pieces, const int weapon_decoration_slots, std::vector<decoration_count> equipped_decorations,
                  std::vector<decoration_count> plate_decorations, const int free_1_slots, const int free_2_slots, const int free_3_slots, const int free_plate_slots,
                  std::vector<std::string> reached_thresholds)
            : pieces(std::move(pieces)), weapon_decoration_slots(weapon_decoration_slots), equipped_decorations(std::move(equipped_decorations)),
              plate_decorations(std::move(plate_decorations)), free_1_slots(free_1_slots), free_2_slots(free_2_slots), free_3_slots(free_3_slots),
              free_plate_slots(free_plate_slots), reached_thresholds(std::move(reached_thresholds)) {
        }

        [[nodiscard]] const std::array<std::string, 5>& get_pieces() const {
            return pieces;
        }

        [[nodiscard]] int get_weapon_decoration_slots() const {
            return weapon_decoration_slots;
        }

        [[nodiscard]] const std::vector<decoration_count>& get_equipped_decorations() const {
            return equipped_decorations;
        }

        [[nodiscard]] const std::vector<decoration_count>& get_plate_decorations() const {
            return plate_decorations;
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

        [[nodiscard]] const std::vector<std::string>& get_reached_thresholds() const {
            return reached_thresholds;
        }

        [[nodiscard]] bool operator==(const saved_set& other) const = default;
    };
} // user_data

#endif //MHFU_APP_SAVED_SET_H
