//
// A set the player keeps as a goal, with its name and when it was saved.
//

#ifndef MHFU_APP_GOAL_SET_H
#define MHFU_APP_GOAL_SET_H

#include <string>
#include <utility>

#include "goal_content.h"

namespace user_data {
    class goal_set {
    private:
        int id;
        std::string saved_at;
        std::string name;
        goal_content content;

    public:
        goal_set(const int id, std::string saved_at, std::string name, goal_content content)
            : id(id), saved_at(std::move(saved_at)), name(std::move(name)), content(std::move(content)) {
        }

        [[nodiscard]] int get_id() const {
            return id;
        }

        [[nodiscard]] const std::string& get_saved_at() const {
            return saved_at;
        }

        [[nodiscard]] const std::string& get_name() const {
            return name;
        }

        [[nodiscard]] const goal_content& get_content() const {
            return content;
        }

        [[nodiscard]] bool operator==(const goal_set&) const = default;
    };
} // user_data

#endif //MHFU_APP_GOAL_SET_H
