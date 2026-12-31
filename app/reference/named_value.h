//
// The value a word of the game data stands for.
//

#ifndef MHFU_APP_NAMED_VALUE_H
#define MHFU_APP_NAMED_VALUE_H

#include <algorithm>
#include <array>
#include <format>
#include <stdexcept>
#include <string_view>
#include <utility>

namespace user_data {
    template <typename Value, std::size_t Count>
    [[nodiscard]] Value named_value(const std::array<std::pair<std::string_view, Value>, Count>& names, const std::string_view name) {
        const auto found = std::ranges::find(names, name, &std::pair<std::string_view, Value>::first);
        if (found == names.end()) {
            throw std::runtime_error(std::format("The game data has the unknown word {}", name));
        }
        return found->second;
    }
} // user_data

#endif //MHFU_APP_NAMED_VALUE_H
