//
// What an exception means for the player, the technical text kept for Details.
//

#ifndef MHFU_APP_PROBLEM_OF_H
#define MHFU_APP_PROBLEM_OF_H

#include <exception>

#include "notice_subject.h"
#include "problem.h"

namespace notices {
    [[nodiscard]] problem problem_of(const std::exception& failure, notice_subject subject, file_use use = file_use::read);
}

#endif //MHFU_APP_PROBLEM_OF_H
