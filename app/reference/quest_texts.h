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
        std::string failure;
        std::string description;
        std::string monsters;
        std::string client;
        ////

    public:
        // in the order of the game
        quest_texts(std::string name, std::string goal, std::string failure, std::string description, std::string monsters, std::string client)
            : name(std::move(name)), goal(std::move(goal)), failure(std::move(failure)), description(std::move(description)), monsters(std::move(monsters)), client(std::move(client)) {
        }

        [[nodiscard]] const std::string& get_name() const {
            return name;
        }

        [[nodiscard]] const std::string& get_goal() const {
            return goal;
        }

        // how it is lost
        [[nodiscard]] const std::string& get_failure() const {
            return failure;
        }

        // the ones the game names, not all that are there
        [[nodiscard]] const std::string& get_monsters() const {
            return monsters;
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
