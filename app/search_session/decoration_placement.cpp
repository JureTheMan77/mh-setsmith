#include "decoration_placement.h"

#include <algorithm>
#include <functional>

namespace user_data {
    namespace {
        constexpr std::size_t PLATE = 1;

        struct jewel {
            int id;
            int size;
        };

        std::vector<jewel> jewels_of(const std::map<int, int>& decorations, const std::map<int, data_structures::decoration>& lookup) {
            std::vector<jewel> jewels;
            for (const auto& [id, count] : decorations) {
                const auto found = lookup.find(id);
                const int size = found != lookup.end() ? found->second.get_slot_size() : 0;
                for (int copy = 0; copy < count; copy++) {
                    jewels.push_back({id, size});
                }
            }
            // the big ones first, they have the fewest places
            std::ranges::stable_sort(jewels, std::ranges::greater(), &jewel::size);
            return jewels;
        }

        // accepts a placement once every jewel has a place
        using check = std::function<bool(const std::array<int, 6>&)>;

        // tries every container for every jewel, a set has six containers and few jewels; equal jewels take containers in order, so no order is tried twice
        bool place(const std::vector<jewel>& jewels, const std::size_t next, const std::size_t first_place, const std::vector<std::size_t>& allowed, std::array<int, 6>& room,
                   std::array<std::vector<int>, 6>& containers, const check& accept, std::size_t& steps_left) {
            if (steps_left == 0) {
                return false;
            }
            steps_left--;
            if (next == jewels.size()) {
                return accept(room);
            }
            const jewel& current = jewels.at(next);
            for (std::size_t place_index = first_place; place_index < allowed.size(); place_index++) {
                const std::size_t container = allowed.at(place_index);
                if (room.at(container) < current.size) {
                    continue;
                }
                room.at(container) -= current.size;
                containers.at(container).push_back(current.id);
                const bool same_next = next + 1 < jewels.size() && jewels.at(next + 1).id == current.id;
                if (place(jewels, next + 1, same_next ? place_index : 0, allowed, room, containers, accept, steps_left)) {
                    return true;
                }
                containers.at(container).pop_back();
                room.at(container) += current.size;
            }
            return false;
        }
    }

    std::array<int, 4> free_by_size(const std::array<int, 6>& left, const std::span<const std::size_t> containers) {
        std::array<int, 4> by_size = {0, 0, 0, 0};
        for (const std::size_t container : containers) {
            by_size.at(std::clamp(left.at(container), 0, 3))++;
        }
        return by_size;
    }

    decoration_placement place_decorations(const data_structures::armor_set& set, const std::map<int, data_structures::decoration>& lookup) {
        std::array<int, 6> room = {set.get_helmet()->get_decoration_slots(), set.get_plate()->get_decoration_slots(), set.get_gauntlets()->get_decoration_slots(),
                                   set.get_waist()->get_decoration_slots(), set.get_leggings()->get_decoration_slots(), set.get_weapon_decoration_slots()};
        std::array<std::vector<int>, 6> containers;
        bool complete = true;
        std::vector<std::size_t> equipped_places = {0, 2, 3, 4, decoration_placement::WEAPON};
        std::size_t steps_used = 0;
        if (set.has_torso_inc()) {
            std::size_t plate_steps = decoration_placement::PASS_STEPS;
            complete = place(jewels_of(set.get_plate_decorations(), lookup), 0, 0, {PLATE}, room, containers, [](const std::array<int, 6>&) { return true; }, plate_steps);
            steps_used = decoration_placement::PASS_STEPS - plate_steps;
        }
        else {
            equipped_places.insert(equipped_places.begin() + 1, PLATE);
        }
        // the room the searcher counted: containers by the slots they have left, the plate apart under Torso Inc
        const auto as_searched = [&set, &equipped_places](const std::array<int, 6>& left) {
            const std::array<int, 4> by_size = free_by_size(left, equipped_places);
            return by_size.at(1) == set.get_free_1_slots() && by_size.at(2) == set.get_free_2_slots() && by_size.at(3) == set.get_free_3_slots() &&
                (!set.has_torso_inc() || left.at(PLATE) == set.get_free_plate_slots());
        };
        const std::vector<jewel> equipped = jewels_of(set.get_equipped_decorations(), lookup);
        std::size_t searched_steps = decoration_placement::PASS_STEPS;
        const bool searched = complete && place(equipped, 0, 0, equipped_places, room, containers, as_searched, searched_steps);
        steps_used = std::max(steps_used, decoration_placement::PASS_STEPS - searched_steps);
        if (searched) {
            return {std::move(containers), room, true, true, steps_used};
        }
        // the searcher's room cannot be met, any place for every jewel will do
        std::size_t any_steps = decoration_placement::PASS_STEPS;
        complete = complete && place(equipped, 0, 0, equipped_places, room, containers, [](const std::array<int, 6>&) { return true; }, any_steps);
        steps_used = std::max(steps_used, decoration_placement::PASS_STEPS - any_steps);
        return {std::move(containers), room, complete, false, steps_used};
    }
} // user_data
