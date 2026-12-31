//
// Something seen in the reference, how far down it was read and what was looked for in it.
//

#ifndef MHFU_APP_REFERENCE_PLACE_H
#define MHFU_APP_REFERENCE_PLACE_H

#include <utility>
#include <vector>

#include "reference_subject.h"

namespace user_data {
    class reference_place {
    private:
        //// these fields cannot be changed
        reference_subject subject;
        int scroll;
        std::vector<reference_subject> sought;
        ////

    public:
        explicit reference_place(const reference_subject& subject, const int scroll = 0, std::vector<reference_subject> sought = {}) : subject(subject), scroll(scroll), sought(std::move(sought)) {
        }

        [[nodiscard]] const reference_subject& get_subject() const {
            return subject;
        }

        [[nodiscard]] int get_scroll() const {
            return scroll;
        }

        // the items and the monsters that are looked for in a zone
        [[nodiscard]] const std::vector<reference_subject>& get_sought() const {
            return sought;
        }

        [[nodiscard]] bool operator==(const reference_place&) const = default;
    };
} // user_data

#endif //MHFU_APP_REFERENCE_PLACE_H
