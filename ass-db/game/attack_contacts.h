//
// Counts what reaches a hunter that stands beside a part of a monster and does not move until the monster does something else.
//

#ifndef MHFU_ASS_DB_ATTACK_CONTACTS_H
#define MHFU_ASS_DB_ATTACK_CONTACTS_H

#include <array>
#include <cstddef>
#include <optional>
#include <vector>

#include "monster.h"
#include "monster_attacks.h"

namespace game {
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

    // Attacks that reach the hunter at the same time are one contact with the worst of each.
    struct counted_contact {
        int part;
        int place; // of the five in a half circle around the part
        int kind; // as of monster_attack
        int push;
        bool needs_guard_inc;
        int frames; // from the first touch to the last
        std::optional<int> away; // to the nearest place that nothing of it touches

        bool operator==(const counted_contact&) const = default;
    };

    struct counted_fight {
        int frames;
        std::vector<counted_contact> contacts;
    };

    class contact_counter {
    public:
        // from the edge of the part to the middle of the hunter
        explicit contact_counter(double distance);

        // the hunter takes its places, when the monster begins an action
        void stand(const body_places& body);
        // a frame of the fight, needs places
        void add(const std::vector<monster_attack>& now);
        [[nodiscard]] counted_fight finish() const;

    private:
        static constexpr std::size_t parts = 7;
        static constexpr std::size_t places = 5;

        struct spot {
            double x;
            double z;
            double ground;
        };

        struct touch {
            int first;
            int last;
            spot where; // at the first one
        };

        struct seen_attack {
            monster_attack attack; // with all of its shapes from the first frame to the last
            std::array<std::array<std::optional<touch>, places>, parts> touches{};
        };

        [[nodiscard]] static std::optional<int> way_out(const spot& from, const std::vector<const seen_attack*>& attacks);

        double distance;
        int frame = 0;
        std::array<std::optional<std::array<spot, places>>, parts> spots{};
        std::vector<seen_attack> seen;
    };

    // of all the fights together, at the place beside every part where the fewest reach the hunter
    [[nodiscard]] std::vector<attack_contact> contacts_of(const std::vector<counted_fight>& fights);
}

#endif //MHFU_ASS_DB_ATTACK_CONTACTS_H
