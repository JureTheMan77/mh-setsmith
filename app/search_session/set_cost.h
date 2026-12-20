//
// What a set still costs the hunter: the rows, money and materials to get it and to upgrade it.
//

#ifndef MHFU_APP_SET_COST_H
#define MHFU_APP_SET_COST_H

#include <algorithm>
#include <cstdint>
#include <utility>
#include <vector>

#include "cost_row.h"
#include "user_data/cost_row_kind.h"
#include "material_need.h"

namespace user_data {
    class set_cost {
    private:
        //// these fields cannot be changed
        std::vector<cost_row> rows; // pieces from helmet to leggings, jewels by name, the weapon
        std::vector<material_need> materials; // to get, by item id
        std::vector<material_need> upgrade_materials; // by item id
        int defence_before;
        int defence_after;
        ////

        [[nodiscard]] std::uint64_t known_price(const cost_row_kind kind) const {
            std::uint64_t total = 0;
            for (const cost_row& row : rows) {
                total += row.get_kind() == kind ? row.get_price().value_or(0) : 0;
            }
            return total;
        }

    public:
        set_cost(std::vector<cost_row> rows, std::vector<material_need> materials, std::vector<material_need> upgrade_materials, const int defence_before,
                 const int defence_after)
            : rows(std::move(rows)), materials(std::move(materials)), upgrade_materials(std::move(upgrade_materials)), defence_before(defence_before),
              defence_after(defence_after) {
        }

        [[nodiscard]] const std::vector<cost_row>& get_rows() const {
            return rows;
        }

        // only what is known
        [[nodiscard]] std::uint64_t get_pieces_price() const {
            return known_price(cost_row_kind::piece);
        }

        [[nodiscard]] std::uint64_t get_decorations_price() const {
            return known_price(cost_row_kind::decoration);
        }

        [[nodiscard]] std::uint64_t get_weapon_price() const {
            return known_price(cost_row_kind::weapon);
        }

        [[nodiscard]] bool has_unknown(const cost_row_kind kind) const {
            return std::ranges::any_of(rows, [&](const cost_row& row) { return row.get_kind() == kind && !row.get_price(); });
        }

        [[nodiscard]] std::uint64_t get_total_price() const {
            return get_pieces_price() + get_decorations_price() + get_weapon_price();
        }

        [[nodiscard]] const std::vector<material_need>& get_materials() const {
            return materials;
        }

        [[nodiscard]] std::uint64_t get_upgrade_price() const {
            std::uint64_t total = 0;
            for (const cost_row& row : rows) {
                total += row.get_upgrade() ? row.get_upgrade()->get_total_price() : 0;
                total += row.get_refit() ? row.get_refit()->get_price() : 0;
            }
            return total;
        }

        [[nodiscard]] const std::vector<material_need>& get_upgrade_materials() const {
            return upgrade_materials;
        }

        // the five pieces at the hunter's levels, without the Defense skill
        [[nodiscard]] int get_defence_before() const {
            return defence_before;
        }

        [[nodiscard]] int get_defence_after() const {
            return defence_after;
        }
    };
} // user_data

#endif //MHFU_APP_SET_COST_H
