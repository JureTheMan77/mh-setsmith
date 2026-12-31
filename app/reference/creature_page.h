//
// Everything the reference tells of a monster, large or small.
//

#ifndef MHFU_APP_CREATURE_PAGE_H
#define MHFU_APP_CREATURE_PAGE_H

#include <string>
#include <utility>
#include <vector>

#include "creature_break.h"
#include "creature_gain.h"
#include "creature_part.h"
#include "creature_status.h"
#include "health_range.h"

namespace user_data {
    class creature_page {
    private:
        //// these fields cannot be changed
        std::string name;
        std::string type;
        int icon;
        bool large;
        std::vector<creature_part> parts;
        std::vector<creature_break> breaks;
        std::vector<creature_status> statuses;
        std::vector<creature_gain> gains;
        std::vector<health_range> healths;
        std::vector<int> quests;
        ////

    public:
        creature_page(std::string name, std::string type, const int icon, const bool large, std::vector<creature_part> parts, std::vector<creature_break> breaks, std::vector<creature_status> statuses, std::vector<creature_gain> gains, std::vector<health_range> healths, std::vector<int> quests)
            : name(std::move(name)), type(std::move(type)), icon(icon), large(large), parts(std::move(parts)), breaks(std::move(breaks)), statuses(std::move(statuses)), gains(std::move(gains)), healths(std::move(healths)), quests(std::move(quests)) {
        }

        [[nodiscard]] const std::string& get_name() const {
            return name;
        }

        // "Flying Wyvern"
        [[nodiscard]] const std::string& get_type() const {
            return type;
        }

        // the cell of its picture, as MONSTER.ICON
        [[nodiscard]] int get_icon() const {
            return icon;
        }

        [[nodiscard]] bool is_large() const {
            return large;
        }

        // only the ones that can be hit
        [[nodiscard]] const std::vector<creature_part>& get_parts() const {
            return parts;
        }

        // in the order of the game
        [[nodiscard]] const std::vector<creature_break>& get_breaks() const {
            return breaks;
        }

        // one that is not here never takes hold
        [[nodiscard]] const std::vector<creature_status>& get_statuses() const {
            return statuses;
        }

        // by rank, then by way
        [[nodiscard]] const std::vector<creature_gain>& get_gains() const {
            return gains;
        }

        // by rank, only the ones it is met in
        [[nodiscard]] const std::vector<health_range>& get_healths() const {
            return healths;
        }

        // the numbers of the quests it is in, by section and stars
        [[nodiscard]] const std::vector<int>& get_quests() const {
            return quests;
        }
    };
} // user_data

#endif //MHFU_APP_CREATURE_PAGE_H
