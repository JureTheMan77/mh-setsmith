//
// What the history of the Skills box keeps: the condition tree and the group the skill list adds to.
//

#ifndef SETSMITH_SKILLS_STATE_H
#define SETSMITH_SKILLS_STATE_H

#include "user_data/condition_group.h"
#include "user_data/condition_tree.h"

struct skills_state {
    user_data::condition_group tree;
    user_data::group_path selected;

    [[nodiscard]] bool operator==(const skills_state& other) const = default;
};

#endif //SETSMITH_SKILLS_STATE_H
