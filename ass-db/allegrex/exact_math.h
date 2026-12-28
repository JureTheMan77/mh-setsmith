//
// Functions of angles in quarter turns. The ones of the C library differ in the last bits from system to system, these do not.
//

#ifndef MHFU_ASS_DB_EXACT_MATH_H
#define MHFU_ASS_DB_EXACT_MATH_H

namespace allegrex {
    [[nodiscard]] double sine(double quarter_turns);
    [[nodiscard]] double cosine(double quarter_turns);
    // in quarter turns, not a number outside -1 to 1
    [[nodiscard]] double arcsine(double value);
} // allegrex

#endif //MHFU_ASS_DB_EXACT_MATH_H
