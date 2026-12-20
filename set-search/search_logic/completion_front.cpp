//
// the profiles no other profile of the same type beats, enough to tell whether any completion of a partial set has the slots it needs
//

#include "completion_front.h"

#include <algorithm>
#include <limits>
#include <ranges>

namespace search_logic {
    namespace {
        constexpr size_t plate_index = static_cast<size_t>(data_structures::armor_piece_type::PLATE);

        // a completion with better in place of worse never needs more slots than it has, Torso Inc must match as it multiplies the plate
        // only the compared thresholds count: the slot check skips those up to 0 and those on no branch
        bool dominates(const piece_profile& better, const piece_profile& worse, const std::vector<bool>& compared) {
            if (better.has_torso_inc() != worse.has_torso_inc() || better.get_decoration_slots() < worse.get_decoration_slots()) {
                return false;
            }
            for (const auto& [counts, better_points, worse_points] : std::views::zip(compared, better.get_wanted_points(), worse.get_wanted_points())) {
                if (counts && better_points < worse_points) {
                    return false;
                }
            }
            return true;
        }
    }

    completion_front::completion_front(const std::array<std::vector<piece_group>, 5>& groups, const condition_branches& condition_arg,
                                       const std::map<int, double>& points_per_slot_per_skill)
        : condition(condition_arg) {
        for (const data_structures::skill_threshold& threshold : condition.get_thresholds()) {
            threshold_values.push_back(threshold.get_value());
            const auto found = points_per_slot_per_skill.find(threshold.get_skill_id());
            points_per_slot.push_back(found == points_per_slot_per_skill.end() ? 0.0 : found->second);
        }
        std::vector<bool> compared(threshold_values.size(), false);
        for (const std::vector<std::size_t>& branch : condition.get_branches()) {
            for (const std::size_t index : branch) {
                compared.at(index) = threshold_values.at(index) > 0;
            }
        }
        for (size_t type_index = 0; type_index < groups.size(); type_index++) {
            std::vector<piece_profile> rows;
            for (const piece_group& group : groups.at(type_index)) {
                const piece_profile& profile = group.get_profile();
                rows.emplace_back(profile.get_wanted_points(), profile.get_decoration_slots(), profile.has_torso_inc(), std::vector<int>{});
            }
            // of rows that dominate each other the first stays
            for (size_t index = 0; index < rows.size(); index++) {
                bool dominated = false;
                for (size_t other = 0; other < rows.size() && !dominated; other++) {
                    dominated = other != index && dominates(rows.at(other), rows.at(index), compared) &&
                                (other < index || !dominates(rows.at(index), rows.at(other), compared));
                }
                if (!dominated) {
                    front.at(type_index).push_back(rows.at(index));
                }
            }
            if (front.at(type_index).empty()) {
                best_points.at(type_index).assign(threshold_values.size(), 0);
                continue;
            }
            best_points.at(type_index) = front.at(type_index).front().get_wanted_points();
            for (const piece_profile& row : front.at(type_index)) {
                best_slots.at(type_index) = std::max(best_slots.at(type_index), row.get_decoration_slots());
                best_torso_inc.at(type_index) = std::max(best_torso_inc.at(type_index), row.has_torso_inc() ? 1 : 0);
                for (auto&& [best, wanted] : std::views::zip(best_points.at(type_index), row.get_wanted_points())) {
                    best = std::max(best, wanted);
                }
            }
        }
    }

    bool completion_front::may_fit(const partial_set& partial, const std::array<const piece_profile*, 5>& rows, const size_t next_type) const {
        const auto is_chosen = [&](const size_t type_index) {
            return partial.is_chosen(static_cast<data_structures::armor_piece_type>(type_index));
        };
        int factor_low = 1 + partial.get_torso_inc_count();
        int factor_high = factor_low;
        int slots_without_plate = partial.get_slots_without_plate();
        for (size_t type_index = 0; type_index < front.size(); type_index++) {
            if (is_chosen(type_index)) {
                continue;
            }
            if (type_index < next_type) {
                const int torso_inc = rows.at(type_index)->has_torso_inc() ? 1 : 0;
                factor_low += torso_inc;
                factor_high += torso_inc;
                slots_without_plate += type_index == plate_index ? 0 : rows.at(type_index)->get_decoration_slots();
            }
            else {
                // a type without candidates has no completion
                if (front.at(type_index).empty()) {
                    return false;
                }
                factor_high += best_torso_inc.at(type_index);
                slots_without_plate += type_index == plate_index ? 0 : best_slots.at(type_index);
            }
        }
        const bool plate_chosen = is_chosen(plate_index);
        const piece_profile* plate_row = !plate_chosen && plate_index < next_type ? rows.at(plate_index) : nullptr;
        int plate_slots = best_slots.at(plate_index);
        if (plate_chosen) {
            plate_slots = partial.get_plate_slots();
        }
        else if (plate_row != nullptr) {
            plate_slots = plate_row->get_decoration_slots();
        }
        const int capacity = slots_without_plate + plate_slots * factor_high;

        // summed in the order of the thresholds, as best_value sums them
        const auto slots_of = [&](const size_t index) {
            int points = partial.get_threshold_points().at(index);
            for (size_t type_index = 0; type_index < front.size(); type_index++) {
                if (type_index != plate_index && !is_chosen(type_index)) {
                    points += type_index < next_type ? rows.at(type_index)->get_wanted_points().at(index) : best_points.at(type_index).at(index);
                }
            }
            int plate_points = best_points.at(plate_index).at(index);
            if (plate_chosen) {
                plate_points = partial.get_plate_threshold_points().at(index);
            }
            else if (plate_row != nullptr) {
                plate_points = plate_row->get_wanted_points().at(index);
            }
            // Torso Inc multiplies the plate, which raises positive points and lowers negative ones
            const int missing = threshold_values.at(index) - (points + std::max(plate_points * factor_low, plate_points * factor_high));
            if (missing <= 0) {
                return 0.0;
            }
            if (points_per_slot.at(index) <= 0) {
                return std::numeric_limits<double>::infinity();
            }
            return missing / points_per_slot.at(index);
        };
        return condition.fits(slots_of, capacity);
    }

    bool completion_front::completion_fits(const partial_set& partial, std::array<const piece_profile*, 5>& rows, const size_t type_index) const {
        // the bound with the best of the remaining types prunes, with a row for every type it is the exact check
        if (!may_fit(partial, rows, type_index)) {
            return false;
        }
        if (type_index == front.size()) {
            return true;
        }
        if (partial.is_chosen(static_cast<data_structures::armor_piece_type>(type_index))) {
            return completion_fits(partial, rows, type_index + 1);
        }
        for (const piece_profile& row : front.at(type_index)) {
            rows.at(type_index) = &row;
            if (completion_fits(partial, rows, type_index + 1)) {
                return true;
            }
        }
        return false;
    }

    bool completion_front::fits(const partial_set& partial) const {
        std::array<const piece_profile*, 5> rows{};
        return completion_fits(partial, rows, 0);
    }
} // search_logic
