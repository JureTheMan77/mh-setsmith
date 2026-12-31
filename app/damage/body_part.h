//
// The parts of the monsters. The game has no names for them, these are told from where the spheres of a part are on the body.
//

#ifndef MHFU_APP_BODY_PART_H
#define MHFU_APP_BODY_PART_H

#include <optional>
#include <vector>

namespace user_data {
    enum class body_part {
        head,
        neck,
        back,
        belly,
        tail,
        wings,
        legs,
        back_and_tail_fin,
        fins,
        body,
        back_and_tail,
        feet,
        shell,
        claws,
        arms,
        front_legs,
        hind_legs,
        horn,
        front_tentacles,
        side_tentacles,
        blades
    };

    // By CREATURE.ID, in the order of the parts. Nothing for a part without a body or one that is not a single place, without any for a monster of one part.
    [[nodiscard]] std::vector<std::optional<body_part>> body_parts_of(int monster_id);
} // user_data

#endif //MHFU_APP_BODY_PART_H
