//
// The coatings a bow takes.
//

#ifndef MHFU_APP_BOW_COATINGS_H
#define MHFU_APP_BOW_COATINGS_H

#include <map>
#include <ranges>
#include <utility>

#include "coating_kind.h"

namespace user_data {
    class bow_coatings {
    private:
        //// these fields cannot be changed
        std::map<coating_kind, bool> kinds; // whether the bow raises the coating
        ////

    public:
        // a bow that takes none of them
        bow_coatings() = default;

        explicit bow_coatings(std::map<coating_kind, bool> kinds) : kinds(std::move(kinds)) {
        }

        [[nodiscard]] bool has_power() const {
            return kinds.contains(coating_kind::power);
        }

        [[nodiscard]] bool has_poison() const {
            return kinds.contains(coating_kind::poison);
        }

        // whether the bow raises the poison
        [[nodiscard]] bool is_poison_improved() const {
            const auto poison = kinds.find(coating_kind::poison);
            return poison != kinds.end() && poison->second;
        }

        // in the order of coating_kind
        [[nodiscard]] auto get_kinds() const {
            return std::views::keys(kinds);
        }
    };
} // user_data

#endif //MHFU_APP_BOW_COATINGS_H
