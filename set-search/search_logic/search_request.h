//
// what one search looks for: the condition, the hunter and the limits, each number named where it is set
//

#ifndef MHFU_SET_SEARCH_SEARCH_REQUEST_H
#define MHFU_SET_SEARCH_SEARCH_REQUEST_H
#include <cstdint>
#include <utility>

#include "hunter_class.h"
#include "hunter_sex.h"
#include "threshold_group.h"

namespace search_logic {
    class search_request {
    public:
        static constexpr std::uint32_t DEFAULT_MAX_SOLUTIONS = 100;
        static constexpr int DEFAULT_MAX_NEGATIVE_THRESHOLDS = 1000;

    private:
        threshold_group condition;
        hunter_class hunter;
        hunter_sex sex;
        int weapon_decoration_slots = 0;
        std::uint32_t max_solutions = DEFAULT_MAX_SOLUTIONS;
        int max_negative_thresholds = DEFAULT_MAX_NEGATIVE_THRESHOLDS;

    public:
        search_request(threshold_group condition_arg, const hunter_class hunter_arg, const hunter_sex sex_arg)
            : condition(std::move(condition_arg)), hunter(hunter_arg), sex(sex_arg) {
        }

        [[nodiscard]] search_request with_condition(threshold_group condition_arg) const {
            search_request copy = *this;
            copy.condition = std::move(condition_arg);
            return copy;
        }

        [[nodiscard]] search_request with_hunter_class(const hunter_class hunter_arg) const {
            search_request copy = *this;
            copy.hunter = hunter_arg;
            return copy;
        }

        [[nodiscard]] search_request with_weapon_decoration_slots(const int slots) const {
            search_request copy = *this;
            copy.weapon_decoration_slots = slots;
            return copy;
        }

        [[nodiscard]] search_request with_max_solutions(const std::uint32_t count) const {
            search_request copy = *this;
            copy.max_solutions = count;
            return copy;
        }

        [[nodiscard]] search_request with_max_negative_thresholds(const int count) const {
            search_request copy = *this;
            copy.max_negative_thresholds = count;
            return copy;
        }

        [[nodiscard]] const threshold_group& get_condition() const {
            return condition;
        }

        [[nodiscard]] hunter_class get_hunter_class() const {
            return hunter;
        }

        [[nodiscard]] hunter_sex get_hunter_sex() const {
            return sex;
        }

        [[nodiscard]] int get_weapon_decoration_slots() const {
            return weapon_decoration_slots;
        }

        [[nodiscard]] std::uint32_t get_max_solutions() const {
            return max_solutions;
        }

        [[nodiscard]] int get_max_negative_thresholds() const {
            return max_negative_thresholds;
        }
    };
} // search_logic

#endif //MHFU_SET_SEARCH_SEARCH_REQUEST_H
