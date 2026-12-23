//
// What the folded card of a set shows
//

#ifndef MHFU_APP_SET_OVERVIEW_H
#define MHFU_APP_SET_OVERVIEW_H

#include <string>
#include <utility>
#include <vector>

#include "data_structures/armor_set.h"

namespace user_data {
    class set_overview {
    private:
        int defence;
        // reached positive thresholds that were wanted
        std::vector<std::string> wanted;
        // reached thresholds with a negative value
        std::vector<std::string> penalties;
        // reached positive thresholds that were not wanted
        std::vector<std::string> extras;
        bool torso_inc;
        // jewels placed in the set, a jewel in the plate under Torso Inc counts once
        int decoration_count;

    public:
        set_overview(const int defence, std::vector<std::string> wanted, std::vector<std::string> penalties, std::vector<std::string> extras, const bool torso_inc,
                     const int decoration_count)
            : defence(defence), wanted(std::move(wanted)), penalties(std::move(penalties)), extras(std::move(extras)), torso_inc(torso_inc), decoration_count(decoration_count) {
        }

        [[nodiscard]] int get_defence() const {
            return defence;
        }

        [[nodiscard]] const std::vector<std::string>& get_wanted() const {
            return wanted;
        }

        [[nodiscard]] const std::vector<std::string>& get_penalties() const {
            return penalties;
        }

        [[nodiscard]] const std::vector<std::string>& get_extras() const {
            return extras;
        }

        [[nodiscard]] bool has_torso_inc() const {
            return torso_inc;
        }

        [[nodiscard]] int get_decoration_count() const {
            return decoration_count;
        }
    };

    [[nodiscard]] set_overview overview_of(const data_structures::armor_set& set, const std::vector<std::string>& desired_thresholds);
} // user_data

#endif //MHFU_APP_SET_OVERVIEW_H
