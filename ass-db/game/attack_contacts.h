//
// Counts what reaches the hunter a monster fights with.
//

#ifndef MHFU_ASS_DB_ATTACK_CONTACTS_H
#define MHFU_ASS_DB_ATTACK_CONTACTS_H

#include <array>
#include <optional>
#include <vector>

#include "monster.h"
#include "monster_attacks.h"

namespace game {
    struct hunter_spot {
        double x;
        double z;
        double ground; // under the feet
    };

    // seen from above
    struct part_place {
        double x;
        double z;
        double radius;
    };

    struct body_places {
        double x; // the middle of the monster
        double z;
        double hunter_x;
        double hunter_z;
        double ground; // its height
        std::array<std::optional<part_place>, 7> parts;
    };

    // Where a hunter attacks the part, so far from its edge: on its outer side, a part in the middle from where the hunter is. None without the part.
    [[nodiscard]] std::optional<part_place> spot_beside(const body_places& body, int part, double distance);

    // Attacks that reach the hunter at the same time are one contact with the worst of each.
    struct counted_contact {
        int kind; // as of monster_attack
        int push;
        bool needs_guard_inc;
        int frames; // from the first touch to the last
        std::optional<int> away; // to the nearest place that nothing of it touches
        int might = 0; // as of monster_attack

        bool operator==(const counted_contact&) const = default;
    };

    struct counted_fight {
        int frames;
        std::vector<counted_contact> contacts;
    };

    class contact_counter {
    public:
        // a frame of the fight and where the hunter is in it
        void add(const std::vector<monster_attack>& now, const hunter_spot& hunter);
        [[nodiscard]] counted_fight finish() const;

    private:
        struct touch {
            int first;
            int last;
            hunter_spot where; // at the first one
            // the worst of what touched, a blow and the wind around it are one attack
            int kind;
            int push;
            bool needs_guard_inc;
            int might;
        };

        struct seen_attack {
            monster_attack attack; // with all of its shapes from the first frame to the last
            std::optional<touch> touched{};
        };

        [[nodiscard]] static std::optional<int> way_out(const hunter_spot& from, const std::vector<const seen_attack*>& attacks);

        int frame = 0;
        std::vector<seen_attack> seen;
    };

    // of all the fights at the part together
    [[nodiscard]] std::vector<attack_contact> contacts_of(int part, const std::vector<counted_fight>& fights);
}

#endif //MHFU_ASS_DB_ATTACK_CONTACTS_H
