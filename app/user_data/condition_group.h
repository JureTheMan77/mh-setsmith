//
// a group of the condition tree as the window keeps it: at least N of the thresholds and groups below, with a name and a switch
//

#ifndef MHFU_APP_CONDITION_GROUP_H
#define MHFU_APP_CONDITION_GROUP_H
#include <cstddef>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "condition_leaf.h"

namespace user_data {
    class condition_group {
    private:
        // empty when the player gave none
        std::string name;
        // nothing means every enabled child
        std::optional<std::size_t> at_least;
        bool enabled;
        std::vector<condition_leaf> leaves;
        std::vector<condition_group> groups;

    public:
        condition_group(std::string name, const std::optional<std::size_t> at_least, const bool enabled, std::vector<condition_leaf> leaves, std::vector<condition_group> groups)
            : name(std::move(name)), at_least(at_least), enabled(enabled), leaves(std::move(leaves)), groups(std::move(groups)) {
        }

        // the top of a search without groups, every threshold enabled
        static condition_group all_of(const std::vector<std::string>& names) {
            std::vector<condition_leaf> leaves;
            for (const std::string& one : names) {
                leaves.emplace_back(one);
            }
            return {"", std::nullopt, true, std::move(leaves), {}};
        }

        [[nodiscard]] const std::string& get_name() const {
            return name;
        }

        [[nodiscard]] std::optional<std::size_t> get_at_least() const {
            return at_least;
        }

        [[nodiscard]] bool is_enabled() const {
            return enabled;
        }

        [[nodiscard]] const std::vector<condition_leaf>& get_leaves() const {
            return leaves;
        }

        [[nodiscard]] const std::vector<condition_group>& get_groups() const {
            return groups;
        }

        [[nodiscard]] bool operator==(const condition_group& other) const = default;
    };
} // user_data

#endif //MHFU_APP_CONDITION_GROUP_H
