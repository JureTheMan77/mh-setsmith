//
// Which piece holds which jewel: the searcher only counts jewels per set, the card shows them per piece
//

#ifndef MHFU_APP_DECORATION_PLACEMENT_H
#define MHFU_APP_DECORATION_PLACEMENT_H

#include <array>
#include <cstddef>
#include <map>
#include <span>
#include <utility>
#include <vector>

#include "data_structures/armor_set.h"
#include "data_structures/decoration.h"

namespace user_data {
    class decoration_placement {
    public:
        // 0 to 4 are the pieces in armor set order, 5 is the weapon
        static constexpr std::size_t WEAPON = 5;
        static constexpr std::array<std::size_t, 6> EVERY_CONTAINER = {0, 1, 2, 3, 4, 5};
        // the steps one pass may take, more jewels than room or free slots out of reach would otherwise have every order tried, the 600 sets of the app tests take at most 712
        static constexpr std::size_t PASS_STEPS = 100000;

    private:
        // one decoration id per jewel
        std::array<std::vector<int>, 6> containers;
        // the slots each container has left
        std::array<int, 6> free_room;
        bool complete;
        // the room left is the room the searcher counted
        bool as_searched;
        // the most steps one pass took
        std::size_t steps_used;

    public:
        decoration_placement(std::array<std::vector<int>, 6> containers, const std::array<int, 6>& free_room, const bool complete, const bool as_searched,
                             const std::size_t steps_used)
            : containers(std::move(containers)), free_room(free_room), complete(complete), as_searched(as_searched), steps_used(steps_used) {
        }

        [[nodiscard]] const std::array<std::vector<int>, 6>& get_containers() const {
            return containers;
        }

        // every jewel found a place
        [[nodiscard]] const std::array<int, 6>& get_free_room() const {
            return free_room;
        }
        [[nodiscard]] bool is_complete() const {
            return complete;
        }
        [[nodiscard]] bool is_as_searched() const {
            return as_searched;
        }
        [[nodiscard]] std::size_t get_steps_used() const {
            return steps_used;
        }
    };

    // the containers by the slots they have left, index 0 to 3, more than 3 counts as 3
    [[nodiscard]] std::array<int, 4> free_by_size(const std::array<int, 6>& left, std::span<const std::size_t> containers);

    // the slot model of the searcher: each piece and the weapon is one container of its slots, under Torso Inc the plate holds only the plate's jewels
    [[nodiscard]] decoration_placement place_decorations(const data_structures::armor_set& set, const std::map<int, data_structures::decoration>& lookup);
} // user_data

#endif //MHFU_APP_DECORATION_PLACEMENT_H
