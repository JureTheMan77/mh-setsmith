//
// One piece, jewel or the weapon of a set, the ways to get it and what the chosen one costs.
//

#ifndef MHFU_APP_COST_ROW_H
#define MHFU_APP_COST_ROW_H

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "bowgun_upgrade.h"
#include "cost_option.h"
#include "user_data/cost_row_kind.h"
#include "data_structures/armor_upgrade.h"
#include "material_need.h"

namespace user_data {
    class cost_row {
    private:
        //// these fields cannot be changed
        cost_row_kind kind;
        int id; // of the piece, jewel or weapon
        std::string name;
        bool owned; // pieces and the weapon
        int have; // jewels the hunter has, 1 or 0 for a piece or the weapon
        int need;
        int attached; // of the jewels the hunter has, those in the equipment; 0 for a piece or the weapon
        std::vector<cost_option> options; // empty when nothing is to get
        std::optional<std::size_t> chosen;
        std::optional<std::uint64_t> price; // nullopt when unknown
        std::vector<material_need> materials; // of the chosen way
        int level; // of an owned piece, otherwise 0
        std::optional<data_structures::armor_upgrade> upgrade; // nullopt at the top
        std::optional<bowgun_upgrade> refit; // only for a bowgun
        ////

    public:
        cost_row(const cost_row_kind kind, const int id, std::string name, const bool owned, const int have, const int need, const int attached, std::vector<cost_option> options,
                 const std::optional<std::size_t> chosen, const std::optional<std::uint64_t> price, std::vector<material_need> materials, const int level,
                 std::optional<data_structures::armor_upgrade> upgrade, std::optional<bowgun_upgrade> refit)
            : kind(kind), id(id), name(std::move(name)), owned(owned), have(have), need(need), attached(attached), options(std::move(options)), chosen(chosen), price(price),
              materials(std::move(materials)), level(level), upgrade(std::move(upgrade)),
              refit(std::move(refit)) {
        }

        [[nodiscard]] cost_row_kind get_kind() const {
            return kind;
        }

        [[nodiscard]] int get_id() const {
            return id;
        }

        [[nodiscard]] const std::string& get_name() const {
            return name;
        }

        [[nodiscard]] bool is_owned() const {
            return owned;
        }

        [[nodiscard]] int get_have() const {
            return have;
        }

        [[nodiscard]] int get_need() const {
            return need;
        }

        [[nodiscard]] int get_attached() const {
            return attached;
        }

        [[nodiscard]] const std::vector<cost_option>& get_options() const {
            return options;
        }

        [[nodiscard]] std::optional<std::size_t> get_chosen() const {
            return chosen;
        }

        [[nodiscard]] std::optional<std::uint64_t> get_price() const {
            return price;
        }

        [[nodiscard]] const std::vector<material_need>& get_materials() const {
            return materials;
        }

        [[nodiscard]] int get_level() const {
            return level;
        }

        [[nodiscard]] const std::optional<data_structures::armor_upgrade>& get_upgrade() const {
            return upgrade;
        }

        [[nodiscard]] const std::optional<bowgun_upgrade>& get_refit() const {
            return refit;
        }
    };
} // user_data

#endif //MHFU_APP_COST_ROW_H
