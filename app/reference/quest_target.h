//
// A monster a quest wants slain or captured.
//

#ifndef MHFU_APP_QUEST_TARGET_H
#define MHFU_APP_QUEST_TARGET_H

namespace user_data {
    class quest_target {
    private:
        //// these fields cannot be changed
        int creature_id;
        int count;
        ////

    public:
        quest_target(const int creature_id, const int count) : creature_id(creature_id), count(count) {
        }

        [[nodiscard]] int get_creature_id() const {
            return creature_id;
        }

        [[nodiscard]] int get_count() const {
            return count;
        }

        [[nodiscard]] bool operator==(const quest_target&) const = default;
    };
} // user_data

#endif //MHFU_APP_QUEST_TARGET_H
