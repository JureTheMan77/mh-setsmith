//
// A problem as a short sentence for the window, the technical text kept for Details.
//

#ifndef SETSMITH_TEXT_OF_H
#define SETSMITH_TEXT_OF_H

#include <exception>

#include "notices/notice_subject.h"
#include "notices/notice_text.h"
#include "notices/problem.h"

class QString;

namespace notices {
    [[nodiscard]] notice_text text_of(const problem& one);
    [[nodiscard]] notice_text text_of(const std::exception& failure, notice_subject subject, file_use use = file_use::read);
    // a sentence that says all
    [[nodiscard]] notice_text just(const QString& sentence);
}

#endif //SETSMITH_TEXT_OF_H
