//
// What the reference can show: a material, decoration, piece or weapon by its database id.
//

#ifndef MHFU_APP_REFERENCE_SUBJECT_H
#define MHFU_APP_REFERENCE_SUBJECT_H

#include <compare>

namespace user_data {
    // in the order of the tabs
    enum class reference_kind { material, decoration, armor, weapon };

    class reference_subject {
    private:
        //// these fields cannot be changed
        reference_kind kind;
        int id; // of ITEM, DECORATIONS, ARMOR_PIECES or WEAPON
        ////

    public:
        reference_subject(const reference_kind kind, const int id) : kind(kind), id(id) {
        }

        [[nodiscard]] reference_kind get_kind() const {
            return kind;
        }

        [[nodiscard]] int get_id() const {
            return id;
        }

        [[nodiscard]] auto operator<=>(const reference_subject&) const = default;
    };
} // user_data

#endif //MHFU_APP_REFERENCE_SUBJECT_H
