//
// The best ways to aim a shot at a monster, by flying it through the spheres of its body as the game does.
//

#ifndef MHFU_APP_AIM_SEARCH_H
#define MHFU_APP_AIM_SEARCH_H

#include <memory>
#include <utility>
#include <vector>

#include "blast.h"
#include "body_sphere.h"
#include "flight.h"
#include "shot_aim.h"
#include "target_part.h"

namespace user_data {
    // how an arrow or a bullet flies and its power in percent of the attack
    using flying_piece = std::pair<flight, int>;

    // For every part the aims whose last piece hits it first, only those that do the most for some share of the raw damage and an element.
    // Aimed from the ground all around the monster, the hits are averages over where between two frames the shot arrives.
    class aim_search {
    private:
        class state;
        std::unique_ptr<state> all;

    public:
        // the body and the parts have to outlive it
        aim_search(const std::vector<body_sphere>& body, const std::vector<target_part>& parts, std::vector<flying_piece> shot, const blast& explosion);
        ~aim_search();

        // looks for them when it is first asked, threads that ask meanwhile help
        [[nodiscard]] const std::vector<std::vector<shot_aim>>& found() const;
    };

    [[nodiscard]] std::vector<std::vector<shot_aim>> aims_at(const std::vector<body_sphere>& body, const std::vector<target_part>& parts, const std::vector<flying_piece>& shot, const blast& explosion = blast());
} // user_data

#endif //MHFU_APP_AIM_SEARCH_H
