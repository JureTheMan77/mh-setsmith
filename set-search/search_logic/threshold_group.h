//
// a condition of the search as a tree: at least N of the thresholds and groups below must hold
//

#ifndef MHFU_SET_SEARCH_THRESHOLD_GROUP_H
#define MHFU_SET_SEARCH_THRESHOLD_GROUP_H
#include <cstddef>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace search_logic {
    class threshold_group {
    private:
        std::vector<std::string> thresholds;
        std::vector<threshold_group> groups;
        // nothing means every child
        std::optional<std::size_t> at_least;

    public:
        threshold_group(std::vector<std::string> thresholds_arg, std::vector<threshold_group> groups_arg, const std::optional<std::size_t> at_least_arg)
            : thresholds(std::move(thresholds_arg)), groups(std::move(groups_arg)), at_least(at_least_arg) {
        }

        // every threshold, no groups, the condition of a search without groups
        static threshold_group all_of(std::vector<std::string> thresholds_arg) {
            return {std::move(thresholds_arg), {}, std::nullopt};
        }

        [[nodiscard]] const std::vector<std::string>& get_thresholds() const {
            return thresholds;
        }

        [[nodiscard]] const std::vector<threshold_group>& get_groups() const {
            return groups;
        }

        [[nodiscard]] std::optional<std::size_t> get_at_least() const {
            return at_least;
        }

        // every threshold of the tree, own thresholds first, then the groups in order, depth first
        [[nodiscard]] std::vector<std::string> all_names() const {
            std::vector<std::string> names = thresholds;
            for (const threshold_group& group : groups) {
                for (std::string& name : group.all_names()) {
                    names.push_back(std::move(name));
                }
            }
            return names;
        }
    };
} // search_logic

#endif //MHFU_SET_SEARCH_THRESHOLD_GROUP_H
