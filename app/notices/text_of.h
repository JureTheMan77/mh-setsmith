//
// An exception as a short sentence for the window, the technical text kept for Details.
//

#ifndef MHFU_APP_TEXT_OF_H
#define MHFU_APP_TEXT_OF_H

#include <exception>

#include "notice_subject.h"
#include "notice_text.h"

namespace notices {
    [[nodiscard]] notice_text text_of(const std::exception& failure, notice_subject subject, file_use use = file_use::read);
}

#endif //MHFU_APP_TEXT_OF_H
