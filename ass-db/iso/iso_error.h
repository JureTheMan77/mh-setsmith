//
// A file that is not the ISO the import needs, with the kind of wrong, what() stays the technical text.
//

#ifndef MHFU_ASS_DB_ISO_ERROR_H
#define MHFU_ASS_DB_ISO_ERROR_H

#include <stdexcept>
#include <string>

namespace iso {
    class iso_error : public std::runtime_error {
    public:
        enum class reason { cannot_open, not_iso, not_fucomplete };

    private:
        reason why;

    public:
        iso_error(reason why, const std::string& what);

        [[nodiscard]] reason get_reason() const;
    };
}

#endif //MHFU_ASS_DB_ISO_ERROR_H
