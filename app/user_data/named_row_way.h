//
// The way the player chose for one row of a goal's cost, the row and the way by name.
//

#ifndef MHFU_APP_NAMED_ROW_WAY_H
#define MHFU_APP_NAMED_ROW_WAY_H

#include <string>
#include <utility>
#include <variant>

#include "named_piece_way.h"
#include "named_weapon_path.h"
#include "user_data/cost_row_kind.h"

namespace user_data {
    // a piece way, the recipe of a jewel or a weapon path, as in cost_way
    using named_way = std::variant<named_piece_way, int, named_weapon_path>;

    class named_row_way {
    private:
        cost_row_kind kind;
        std::string row_name; // of the piece, jewel or weapon
        named_way way;

    public:
        named_row_way(const cost_row_kind kind, std::string row_name, named_way way) : kind(kind), row_name(std::move(row_name)), way(std::move(way)) {
        }

        [[nodiscard]] cost_row_kind get_kind() const {
            return kind;
        }

        [[nodiscard]] const std::string& get_row_name() const {
            return row_name;
        }

        [[nodiscard]] const named_way& get_way() const {
            return way;
        }

        [[nodiscard]] bool operator==(const named_row_way&) const = default;
    };
} // user_data

#endif //MHFU_APP_NAMED_ROW_WAY_H
