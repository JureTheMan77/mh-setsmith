//
// a missing, unknown or out of range argument
//

#ifndef MHFU_SET_SEARCH_USAGE_ERROR_H
#define MHFU_SET_SEARCH_USAGE_ERROR_H
#include <stdexcept>
#include <string>

namespace cli {
    // the caller prints the message together with the usage text
    class usage_error : public std::runtime_error {
    public:
        explicit usage_error(const std::string& message) : std::runtime_error(message) {
        }
    };
} // cli

#endif //MHFU_SET_SEARCH_USAGE_ERROR_H
