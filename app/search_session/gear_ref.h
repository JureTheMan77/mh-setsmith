//
// A piece, weapon or decoration by its database id.
//

#ifndef MHFU_APP_GEAR_REF_H
#define MHFU_APP_GEAR_REF_H

#include <compare>

namespace user_data {
    // in the order a list of gear shows them
    enum class gear_kind { piece, weapon, decoration };

    class gear_ref {
    private:
        //// these fields cannot be changed
        gear_kind kind;
        int id;
        ////

    public:
        gear_ref(const gear_kind kind, const int id) : kind(kind), id(id) {
        }

        [[nodiscard]] gear_kind get_kind() const {
            return kind;
        }

        [[nodiscard]] int get_id() const {
            return id;
        }

        [[nodiscard]] auto operator<=>(const gear_ref&) const = default;
    };
} // user_data

#endif //MHFU_APP_GEAR_REF_H
