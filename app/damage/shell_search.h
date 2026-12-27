//
// Which part the shell of a gunlance hits when its lance hits another one. A shell stands still, so the size of the monster changes only that.
//

#ifndef MHFU_APP_SHELL_SEARCH_H
#define MHFU_APP_SHELL_SEARCH_H

#include <cstddef>
#include <set>
#include <vector>

#include "body_sphere.h"
#include "shell_shape.h"

namespace user_data {
    // For every one of so many parts those the shell can hit from where a thrust hits the part. The later shapes count when the ones before hit nothing.
    [[nodiscard]] std::vector<std::set<std::size_t>> parts_of_shells(const std::vector<body_sphere>& body, std::size_t parts, const shell_shape& thrust, const std::vector<shell_shape>& shell);
} // user_data

#endif //MHFU_APP_SHELL_SEARCH_H
