//
// What the window tells about an error: one short sentence, and the technical text for Details.
//

#ifndef MHFU_APP_NOTICE_TEXT_H
#define MHFU_APP_NOTICE_TEXT_H

#include <string>
#include <utility>

namespace notices {
    class notice_text {
    private:
        std::string sentence;
        // empty when the sentence says all
        std::string details;

    public:
        notice_text(std::string sentence, std::string details) : sentence(std::move(sentence)), details(std::move(details)) {
        }

        [[nodiscard]] const std::string& get_sentence() const {
            return sentence;
        }

        [[nodiscard]] const std::string& get_details() const {
            return details;
        }

        bool operator==(const notice_text&) const = default;
    };
}

#endif //MHFU_APP_NOTICE_TEXT_H
