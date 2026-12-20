//
// the sums of the pieces chosen so far, the plate apart because Torso Inc multiplies it
//

#ifndef MHFU_SET_SEARCH_PARTIAL_SET_H
#define MHFU_SET_SEARCH_PARTIAL_SET_H
#include <array>
#include <cstddef>
#include <ranges>
#include <vector>

#include "../data_structures/armor_piece_type.h"
#include "piece_profile.h"

namespace search_logic {
    class partial_set {
    private:
        std::array<bool, 5> chosen{};
        size_t filled = 0;
        int value = 0;
        // slots of the weapon and the chosen pieces except the plate
        int slots_without_plate = 0;
        int torso_inc_count = 0;
        // points of the chosen pieces except the plate, per desired threshold and per ranking skill
        std::vector<int> threshold_points;
        std::vector<int> ranking_points;
        int plate_slots = 0;
        std::vector<int> plate_threshold_points;
        std::vector<int> plate_ranking_points;

        static void add(std::vector<int>& sums, const std::vector<int>& points) {
            for (auto&& [sum, added] : std::views::zip(sums, points)) {
                sum += added;
            }
        }

    public:
        partial_set(const int weapon_decoration_slots, const size_t threshold_count, const size_t ranking_skill_count)
            : slots_without_plate(weapon_decoration_slots), threshold_points(threshold_count, 0), ranking_points(ranking_skill_count, 0),
              plate_threshold_points(threshold_count, 0), plate_ranking_points(ranking_skill_count, 0) {
        }

        // a copy with one more piece, the type must not be chosen yet
        [[nodiscard]] partial_set with(const data_structures::armor_piece_type type, const piece_profile& profile, const int piece_value) const {
            partial_set next = *this;
            next.chosen.at(static_cast<size_t>(type)) = true;
            next.filled++;
            next.value += piece_value;
            next.torso_inc_count += profile.has_torso_inc() ? 1 : 0;
            if (type == data_structures::armor_piece_type::PLATE) {
                next.plate_slots = profile.get_decoration_slots();
                next.plate_threshold_points = profile.get_wanted_points();
                next.plate_ranking_points = profile.get_ranking_points();
            }
            else {
                next.slots_without_plate += profile.get_decoration_slots();
                add(next.threshold_points, profile.get_wanted_points());
                add(next.ranking_points, profile.get_ranking_points());
            }
            return next;
        }

        [[nodiscard]] bool is_chosen(const data_structures::armor_piece_type type) const {
            return chosen.at(static_cast<size_t>(type));
        }

        [[nodiscard]] size_t get_filled() const {
            return filled;
        }

        [[nodiscard]] int get_value() const {
            return value;
        }

        [[nodiscard]] int get_slots_without_plate() const {
            return slots_without_plate;
        }

        [[nodiscard]] int get_torso_inc_count() const {
            return torso_inc_count;
        }

        [[nodiscard]] const std::vector<int>& get_threshold_points() const {
            return threshold_points;
        }

        [[nodiscard]] const std::vector<int>& get_ranking_points() const {
            return ranking_points;
        }

        [[nodiscard]] int get_plate_slots() const {
            return plate_slots;
        }

        [[nodiscard]] const std::vector<int>& get_plate_threshold_points() const {
            return plate_threshold_points;
        }

        [[nodiscard]] const std::vector<int>& get_plate_ranking_points() const {
            return plate_ranking_points;
        }
    };
} // search_logic

#endif //MHFU_SET_SEARCH_PARTIAL_SET_H
