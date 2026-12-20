//
// Created for the candidates of all five slots
//

#include "piece_pool.h"

#include <algorithm>
#include <format>
#include <ranges>
#include <stdexcept>
#include <utility>

namespace search_logic {
    piece_pool::piece_pool(group_list helmets, group_list plates, group_list gauntlets, group_list waists, group_list leggings)
        : outer_types{data_structures::armor_piece_type::HELMET, data_structures::armor_piece_type::PLATE} {
        // named parameters instead of a filled array, so no caller can shuffle the slots by accident
        candidates.at(static_cast<size_t>(data_structures::armor_piece_type::HELMET)) = std::move(helmets);
        candidates.at(static_cast<size_t>(data_structures::armor_piece_type::PLATE)) = std::move(plates);
        candidates.at(static_cast<size_t>(data_structures::armor_piece_type::GAUNTLETS)) = std::move(gauntlets);
        candidates.at(static_cast<size_t>(data_structures::armor_piece_type::WAIST)) = std::move(waists);
        candidates.at(static_cast<size_t>(data_structures::armor_piece_type::LEGGINGS)) = std::move(leggings);
        choose_outer_types();
    }

    void piece_pool::choose_outer_types() {
        std::array<size_t, work_unit::slot_count> order{};
        for (size_t index = 0; index < order.size(); index++) {
            order.at(index) = index;
        }
        std::sort(order.begin(), order.end(), [this](const size_t left, const size_t right) {
            if (candidates.at(left).size() != candidates.at(right).size()) {
                return candidates.at(left).size() > candidates.at(right).size();
            }
            return left < right;
        });
        // the slot number is the enum value, not the database id, so the cast is the way back
        for (auto&& [type, slot] : std::views::zip(outer_types, order)) {
            type = static_cast<data_structures::armor_piece_type>(slot);
        }
    }

    size_t piece_pool::work_unit_count() const {
        return of(outer_types.at(0)).size() * of(outer_types.at(1)).size();
    }

    work_unit piece_pool::unit_at(const size_t index) const {
        const group_list& first = of(outer_types.at(0));
        const group_list& second = of(outer_types.at(1));
        if (index >= first.size() * second.size()) {
            throw std::out_of_range("There is no unit of work with this number");
        }
        std::array<piece_range, work_unit::slot_count> ranges = {
            piece_range::whole(candidates.at(0)), piece_range::whole(candidates.at(1)), piece_range::whole(candidates.at(2)), piece_range::whole(candidates.at(3)),
            piece_range::whole(candidates.at(4))
        };
        /**
         * The two outer slots are pinned to one group each, the other three keep all their groups.
         * The walk is diagonal and not row by row, so that units running at the same time share neither
         * pinned group. Two workers on the same pieces would hammer the one cache line of their reference
         * counts for every armor set they build, and that alone costs the search most of its parallelism.
         * It stays a bijection: for a fixed first group the shift only rotates the second one.
         */
        const size_t first_index = index % first.size();
        const size_t second_index = (index / first.size() + first_index) % second.size();
        ranges.at(static_cast<size_t>(outer_types.at(0))) = piece_range::single(first, first_index);
        ranges.at(static_cast<size_t>(outer_types.at(1))) = piece_range::single(second, second_index);
        return work_unit(ranges.at(0), ranges.at(1), ranges.at(2), ranges.at(3), ranges.at(4));
    }

    std::uint64_t piece_pool::search_space_size() const {
        std::uint64_t count = 1;
        for (const group_list& groups : candidates) {
            std::uint64_t pieces = 0;
            for (const piece_group& group : groups) {
                pieces += group.get_members().size();
            }
            count *= pieces;
        }
        return count;
    }

    std::string piece_pool::describe_work(const size_t worker_count) const {
        return std::format("{} units of ({}, {}) on {} workers", work_unit_count(), data_structures::armor_piece_type_to_string(outer_types.at(0)),
                           data_structures::armor_piece_type_to_string(outer_types.at(1)), worker_count);
    }
} // search_logic
