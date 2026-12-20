//
// The name of a group of the condition tree in history steps and labels.
//

#ifndef SETSMITH_GROUP_LABEL_H
#define SETSMITH_GROUP_LABEL_H

#include <QString>

#include "user_data/condition_tree.h"

// a group without a name by its place, "group 2.1" for the first group in the second
[[nodiscard]] QString unnamed_group_label(const user_data::group_path& path);

[[nodiscard]] QString group_label(const user_data::condition_group& tree, const user_data::group_path& path);

#endif //SETSMITH_GROUP_LABEL_H
