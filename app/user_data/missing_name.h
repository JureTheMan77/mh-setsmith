//
// a name a saved search holds and the current game data does not know
//

#ifndef MHFU_APP_MISSING_NAME_H
#define MHFU_APP_MISSING_NAME_H
#include <string>
#include <utility>

namespace user_data {
    class missing_name {
    private:
        // what the name is of, the words the searcher uses: skill threshold, armor piece, decoration, item, weapon
        std::string kind;
        std::string name;

    public:
        missing_name(std::string kind, std::string name) : kind(std::move(kind)), name(std::move(name)) {
        }

        [[nodiscard]] const std::string& get_kind() const {
            return kind;
        }

        [[nodiscard]] const std::string& get_name() const {
            return name;
        }

        [[nodiscard]] bool operator==(const missing_name& other) const = default;
    };
} // user_data

#endif //MHFU_APP_MISSING_NAME_H
