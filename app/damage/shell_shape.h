//
// Where a thrust or a shell of a gunlance hits: a round bar straight before the hand that holds it.
//

#ifndef MHFU_APP_SHELL_SHAPE_H
#define MHFU_APP_SHELL_SHAPE_H

namespace user_data {
    class shell_shape {
    private:
        //// these fields cannot be changed
        double radius;
        double from;
        double to;
        ////

    public:
        shell_shape(const double radius, const double from, const double to) : radius(radius), from(from), to(to) {
        }

        [[nodiscard]] double get_radius() const {
            return radius;
        }

        // from the hand
        [[nodiscard]] double get_from() const {
            return from;
        }

        [[nodiscard]] double get_to() const {
            return to;
        }
    };
} // user_data

#endif //MHFU_APP_SHELL_SHAPE_H
