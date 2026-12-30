//
// Something seen in the reference and how far down it was read.
//

#ifndef MHFU_APP_REFERENCE_PLACE_H
#define MHFU_APP_REFERENCE_PLACE_H

#include "reference_subject.h"

namespace user_data {
    class reference_place {
    private:
        //// these fields cannot be changed
        reference_subject subject;
        int scroll;
        ////

    public:
        explicit reference_place(const reference_subject& subject, const int scroll = 0) : subject(subject), scroll(scroll) {
        }

        [[nodiscard]] const reference_subject& get_subject() const {
            return subject;
        }

        [[nodiscard]] int get_scroll() const {
            return scroll;
        }

        [[nodiscard]] bool operator==(const reference_place&) const = default;
    };
} // user_data

#endif //MHFU_APP_REFERENCE_PLACE_H
