//
// What the game writes about a quest, with its line breaks.
//

#ifndef MHFU_APP_QUEST_TEXTS_H
#define MHFU_APP_QUEST_TEXTS_H

#include <string>
#include <utility>

namespace user_data {
    class quest_texts {
    private:
        //// these fields cannot be changed
        std::string name;
        std::string goal;
        std::string client;
        std::string description;
        ////

    public:
        quest_texts(std::string name, std::string goal, std::string client, std::string description)
            : name(std::move(name)), goal(std::move(goal)), client(std::move(client)), description(std::move(description)) {
        }

        [[nodiscard]] const std::string& get_name() const {
            return name;
        }

        [[nodiscard]] const std::string& get_goal() const {
            return goal;
        }

        [[nodiscard]] const std::string& get_client() const {
            return client;
        }

        [[nodiscard]] const std::string& get_description() const {
            return description;
        }

        [[nodiscard]] bool operator==(const quest_texts&) const = default;
    };
} // user_data

#endif //MHFU_APP_QUEST_TEXTS_H
