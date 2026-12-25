#include "weapon_ways.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <string>
#include <tuple>
#include <variant>

#include "set_costing.h"
#include "user_data/weapon_paths.h"

namespace user_data {
    namespace {
        using data_structures::step_kind;

        // the weapons from the start on
        std::span<const int> steps_of(const weapon_path& path) {
            return std::span(path.get_chain()).subspan(path.get_start_index());
        }

        // wherever the ways with the same start and kind part, the next weapon of this one
        std::string through_of(const data_structures::weapon_tree& weapons, const weapon_path& path, const std::vector<weapon_path>& all) {
            const std::span<const int> own = steps_of(path);
            std::vector<std::span<const int>> alike;
            for (const weapon_path& other : all) {
                if (other.get_start() == path.get_start() && steps_of(other).front() == own.front()) {
                    alike.push_back(steps_of(other));
                }
            }
            std::string out;
            for (std::size_t at = 1; at < own.size(); at++) {
                const std::size_t before = alike.size();
                std::erase_if(alike, [&](const std::span<const int> other) { return other.size() <= at || other[at] != own[at]; });
                if (alike.size() < before) {
                    out += (out.empty() ? "" : ", ") + weapon_by_id(weapons, own[at]).get_name();
                }
            }
            return out;
        }

        // the order the cost picks by
        auto rank(const weapon_way& way) {
            const step_kind start = way.get_path().get_start();
            return std::tuple(start == step_kind::draw, way.get_price().value_or(std::numeric_limits<std::uint64_t>::max()), start != step_kind::owned);
        }
    }

    std::vector<weapon_way> weapon_ways(const data_structures::weapon_tree& weapons, const cost_row& row, const owned_list& owned) {
        std::vector<weapon_path> paths;
        for (const cost_option& option : row.get_options()) {
            paths.push_back(std::get<weapon_path>(option.get_way()));
        }
        std::vector<weapon_way> out;
        for (std::size_t index = 0; index < paths.size(); index++) {
            const weapon_path& path = paths.at(index);
            const int start = steps_of(path).front();
            out.emplace_back(path, weapon_by_id(weapons, start).get_name(), through_of(weapons, path, paths), start_text(weapons, start, path.get_start()),
                             row.get_options().at(index).get_price(),
                             needs_of(weapons.cost(path.get_chain(), path.get_start_index(), path.get_start()).get_total_materials(), owned));
        }
        std::ranges::stable_sort(out, {}, rank);
        return out;
    }
} // user_data
