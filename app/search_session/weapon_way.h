//
// One way to a weapon as a row of the table the player picks it from.
//

#ifndef MHFU_APP_WEAPON_WAY_H
#define MHFU_APP_WEAPON_WAY_H

#include <algorithm>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "material_need.h"
#include "user_data/weapon_path.h"

namespace user_data {
    class weapon_way {
    private:
        //// these fields cannot be changed
        weapon_path path;
        std::string start;
        std::string through; // the weapons that tell it from the other ways with this start and how, empty for the only one
        std::string how;
        std::optional<std::uint64_t> price; // nullopt when the game has no price
        std::vector<material_need> materials;
        ////

    public:
        weapon_way(weapon_path path, std::string start, std::string through, std::string how, const std::optional<std::uint64_t> price, std::vector<material_need> materials)
            : path(std::move(path)), start(std::move(start)), through(std::move(through)), how(std::move(how)), price(price), materials(std::move(materials)) {
        }

        [[nodiscard]] const weapon_path& get_path() const {
            return path;
        }

        [[nodiscard]] const std::string& get_start() const {
            return start;
        }

        [[nodiscard]] const std::string& get_through() const {
            return through;
        }

        [[nodiscard]] const std::string& get_how() const {
            return how;
        }

        // the upgrades after the start
        [[nodiscard]] int get_steps() const {
            return static_cast<int>(path.get_chain().size() - 1 - path.get_start_index());
        }

        [[nodiscard]] std::optional<std::uint64_t> get_price() const {
            return price;
        }

        [[nodiscard]] const std::vector<material_need>& get_materials() const {
            return materials;
        }

        // the kinds of materials the hunter has too few of
        [[nodiscard]] int count_missing() const {
            return static_cast<int>(std::ranges::count_if(materials, [](const material_need& one) { return !one.is_covered(); }));
        }
    };
} // user_data

#endif //MHFU_APP_WEAPON_WAY_H
