//
// What the reference can show, by its kind and its database id.
//

#ifndef MHFU_APP_REFERENCE_SUBJECT_H
#define MHFU_APP_REFERENCE_SUBJECT_H

#include <array>
#include <compare>

namespace user_data {
    // in the order of the tabs
    enum class reference_kind { material, decoration, armor, weapon, quest };

    inline constexpr std::array REFERENCE_KINDS = {reference_kind::material, reference_kind::decoration, reference_kind::armor, reference_kind::weapon, reference_kind::quest};

    class reference_subject {
    private:
        //// these fields cannot be changed
        reference_kind kind;
        int id; // of ITEM, DECORATIONS, ARMOR_PIECES, WEAPON or QUESTS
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
