//
// a threshold of the condition tree as the window keeps it, a disabled one stays in the tree and is left out of the search
//

#ifndef MHFU_APP_CONDITION_LEAF_H
#define MHFU_APP_CONDITION_LEAF_H
#include <string>
#include <utility>

namespace user_data {
    class condition_leaf {
    private:
        std::string name;
        bool enabled;

    public:
        condition_leaf(std::string name, const bool enabled = true) : name(std::move(name)), enabled(enabled) {
        }

        [[nodiscard]] const std::string& get_name() const {
            return name;
        }

        [[nodiscard]] bool is_enabled() const {
            return enabled;
        }

        [[nodiscard]] bool operator==(const condition_leaf& other) const = default;
    };
} // user_data

#endif //MHFU_APP_CONDITION_LEAF_H
