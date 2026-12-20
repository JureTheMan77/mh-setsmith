//
// The automatic layout of the condition diagram: the top on the left, every threshold on a row of its own, groups beside their children
//

#ifndef SETSMITH_DIAGRAM_LAYOUT_H
#define SETSMITH_DIAGRAM_LAYOUT_H

#include <vector>

#include "diagram_place.h"
#include "user_data/condition_group.h"

// a group, then its leaves, then its groups, depth first; + group last, in column 1 below everything
[[nodiscard]] std::vector<diagram_place> layout_of(const user_data::condition_group& tree);

#endif //SETSMITH_DIAGRAM_LAYOUT_H
