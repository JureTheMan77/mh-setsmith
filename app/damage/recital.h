//
// Songs played one after another, from the last attack before them to the first one after.
//

#ifndef MHFU_APP_RECITAL_H
#define MHFU_APP_RECITAL_H

#include <map>
#include <set>
#include <utility>

#include "attacker.h"
#include "chain.h"
#include "move_book.h"
#include "target_part.h"

namespace user_data {
    class recital {
    private:
        //// these fields cannot be changed
        chain played;
        std::map<int, double> sounds;
        ////

    public:
        recital(chain played, std::map<int, double> sounds) : played(std::move(played)), sounds(std::move(sounds)) {
        }

        // the swings from note to note hit too
        [[nodiscard]] const chain& get_chain() const {
            return played;
        }

        // the frame every effect begins in
        [[nodiscard]] const std::map<int, double>& get_sounds() const {
            return sounds;
        }
    };

    // the quickest order of the songs with these effects, a swing that would bounce is made beside the monster
    [[nodiscard]] recital play_songs(const attacker& weapon, const target_part& part, int colour, const move_book& book, const std::set<int>& effects);
} // user_data

#endif //MHFU_APP_RECITAL_H
